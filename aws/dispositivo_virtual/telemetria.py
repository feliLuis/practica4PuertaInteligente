"""Ejecuta un sondeo aislado de telemetría MQTT/TLS sin interfaz de actuador."""
import argparse
import json
import re
import ssl
import time
from pathlib import Path
from uuid import uuid4

OBJETO_LABORATORIO = re.compile(r"chapa-inteligente-9[0-9]{3}")
ENDPOINT_AWS = re.compile(r"[a-z0-9]+-ats\.iot\.[a-z0-9-]+\.amazonaws\.com")
MODOS = {"manual", "automatico", "bloqueado"}
RESPUESTAS = ("get/accepted", "get/rejected", "update/delta", "update/accepted", "update/rejected")


def ahora_ms():
    return time.time_ns() // 1_000_000


def validar_destino(configuracion, permitir_aws):
    if not OBJETO_LABORATORIO.fullmatch(configuracion["nombreObjeto"]):
        raise ValueError("Utiliza un objeto virtual exclusivo llamado chapa-inteligente-9xxx")
    servidor, puerto = configuracion["puntoConexion"], configuracion["puerto"]
    if type(puerto) is not int or not 1 <= puerto <= 65535:
        raise ValueError("Puerto MQTT inválido")
    if servidor not in {"localhost", "127.0.0.1", "::1"}:
        if not permitir_aws or not ENDPOINT_AWS.fullmatch(servidor) or puerto != 8883:
            raise ValueError("Utiliza la interfaz local o selecciona explicitamente un endpoint ATS de AWS aislado en el puerto 8883")


def contexto_tls(configuracion):
    contexto = ssl.create_default_context(cafile=configuracion["archivoCA"])
    contexto.minimum_version = ssl.TLSVersion.TLSv1_2
    contexto.load_cert_chain(configuracion["archivoCertificado"], configuracion["archivoClavePrivada"])
    return contexto


class DispositivoVirtual:
    def __init__(self, objeto, reloj=ahora_ms):
        self.reloj = reloj
        self.shadow = f"$aws/things/{objeto}/shadow"
        self.eventos = f"chapa/{objeto}/eventos"
        self.modo_operacion = "automatico"
        self.autocierre = 10
        self.version = -1
        self.instantanea_recibida = False
        self.reporte_aceptado = False
        self.delta_pendiente = None
        self.identificador_reporte = None
        self.configuracion_enviada = None

    def aplicar_configuracion(self, estado, version):
        if not isinstance(estado, dict) or type(version) is not int or version < 0 or version <= self.version:
            return
        modo_operacion = estado.get("modoOperacion")
        segundos = estado.get("segundosAutocierre")
        if isinstance(modo_operacion, str) and modo_operacion in MODOS:
            self.modo_operacion = modo_operacion
        if type(segundos) is int and 5 <= segundos <= 120:
            self.autocierre = segundos
        self.version = version
        if self.configuracion_enviada != (self.modo_operacion, self.autocierre):
            self.reporte_aceptado = False

    def recibir(self, topico, mensaje):
        if not topico.startswith(self.shadow + "/") or not isinstance(mensaje, dict):
            return
        sufijo = topico[len(self.shadow) + 1:]
        token = mensaje.get("clientToken")
        version = mensaje.get("version")
        if sufijo == "update/delta" and type(version) is int:
            if self.instantanea_recibida:
                self.aplicar_configuracion(mensaje.get("state"), version)
            elif self.delta_pendiente is None or version >= self.delta_pendiente["version"]:
                self.delta_pendiente = mensaje
        elif sufijo in {"get/accepted", "get/rejected"} and not self.instantanea_recibida:
            if sufijo == "get/accepted":
                estado = mensaje.get("state", {})
                if not isinstance(estado, dict) or type(version) is not int or version < 0:
                    raise RuntimeError("Instantanea de Shadow mal formada")
                reportado, deseado = estado.get("reported", {}), estado.get("desired", {})
                if not isinstance(reportado, dict) or not isinstance(deseado, dict):
                    raise RuntimeError("Configuracion de Shadow mal formada")
                # Recupera la configuracion anterior; desired prevalece sin tocar ningun actuador.
                configuracion = dict(reportado)
                modo = deseado.get("modoOperacion")
                segundos = deseado.get("segundosAutocierre")
                if isinstance(modo, str) and modo in MODOS:
                    configuracion["modoOperacion"] = modo
                if type(segundos) is int and 5 <= segundos <= 120:
                    configuracion["segundosAutocierre"] = segundos
                self.aplicar_configuracion(configuracion, version)
            elif mensaje.get("code") != 404:
                raise RuntimeError(f"Consulta GET de Shadow rechazada (code {mensaje.get('code')})")
            self.instantanea_recibida = True
            if self.delta_pendiente:
                self.aplicar_configuracion(self.delta_pendiente.get("state"), self.delta_pendiente["version"])
                self.delta_pendiente = None
        elif (sufijo in {"update/accepted", "update/rejected"}
              and self.identificador_reporte is not None and token == self.identificador_reporte):
            if sufijo == "update/rejected":
                raise RuntimeError(f"Actualizacion UPDATE de Shadow rechazada (code {mensaje.get('code')})")
            self.reporte_aceptado = self.configuracion_enviada == (self.modo_operacion, self.autocierre)

    def reporte(self):
        self.identificador_reporte = uuid4().hex
        self.reporte_aceptado = False
        self.configuracion_enviada = (self.modo_operacion, self.autocierre)
        return {
            "state": {"reported": {
                "estadoPuerta": "cerrada", "estadoCerrojo": "desconocido",
                "sensoresDisponibles": True,
                "modoOperacion": self.modo_operacion, "segundosAutocierre": self.autocierre, "marcaTiempo": self.reloj(),
            }},
            "clientToken": self.identificador_reporte,
        }

    def lectura(self):
        marca_tiempo = self.reloj()
        return {
            "idEvento": f"{marca_tiempo}#{uuid4().hex}", "marcaTiempo": marca_tiempo,
            "tipoEvento": "lectura", "origen": "borde", "resultado": "ejecutado", "estadoPuerta": "cerrada",
            "estadoCerrojo": "desconocido", "modoOperacion": self.modo_operacion,
            "segundosAutocierre": self.autocierre, "sensoresDisponibles": True, "motivo": "lectura_periodica",
        }


def ejecutar_sondeo(configuracion, permitir_aws=False):
    validar_destino(configuracion, permitir_aws)
    import paho.mqtt.client as mqtt

    dispositivo = DispositivoVirtual(configuracion["nombreObjeto"])
    cliente = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=configuracion["nombreObjeto"],
                         protocol=mqtt.MQTTv311, reconnect_on_failure=False)
    cliente.tls_set_context(contexto_tls(configuracion))
    fallo = None

    def al_conectar(conexion, datos_usuario, indicadores, motivo, propiedades):
        if motivo.is_failure:
            raise RuntimeError(f"Conexión MQTT rechazada: {motivo}")
        resultado, _ = conexion.subscribe([(f"{dispositivo.shadow}/{sufijo}", 1) for sufijo in RESPUESTAS])
        if resultado != mqtt.MQTT_ERR_SUCCESS:
            raise RuntimeError(f"Fallo la suscripcion MQTT: {resultado}")

    def enviar(topico, contenido):
        resultado = cliente.publish(topico, None if contenido is None else json.dumps(contenido), qos=1)
        if resultado.rc != mqtt.MQTT_ERR_SUCCESS:
            raise RuntimeError(f"Fallo la publicación MQTT: {resultado.rc}")
        return resultado

    def al_suscribir(conexion, datos_usuario, id_mensaje, motivos, propiedades):
        if len(motivos) != len(RESPUESTAS) or any(motivo.is_failure for motivo in motivos):
            raise RuntimeError("Suscripciones MQTT rechazadas")
        enviar(f"{dispositivo.shadow}/get", None)

    def al_recibir_mensaje(conexion, datos_usuario, mensaje):
        try:
            contenido = json.loads(mensaje.payload)
        except (UnicodeDecodeError, json.JSONDecodeError):
            return
        dispositivo.recibir(mensaje.topic, contenido)

    def al_desconectar(conexion, datos_usuario, indicadores_desconexion, motivo, propiedades):
        nonlocal fallo
        if motivo.is_failure:
            fallo = str(motivo)

    cliente.on_connect = al_conectar
    cliente.on_subscribe = al_suscribir
    cliente.on_message = al_recibir_mensaje
    cliente.on_disconnect = al_desconectar

    def esperar_hasta(condicion, descripcion):
        plazo_limite = time.monotonic() + 12
        while not condicion():
            if time.monotonic() >= plazo_limite:
                raise TimeoutError(f"Se agoto la espera de {descripcion}")
            estado_conexion = cliente.loop(timeout=0.25)
            if fallo or estado_conexion != mqtt.MQTT_ERR_SUCCESS:
                raise RuntimeError(f"Fallo la conexión MQTT: {fallo or estado_conexion}")

    try:
        cliente.connect(configuracion["puntoConexion"], configuracion["puerto"], keepalive=20)
        esperar_hasta(lambda: dispositivo.instantanea_recibida, "Instantanea de Shadow")
        enviar(f"{dispositivo.shadow}/update", dispositivo.reporte())
        def reporte_vigente_aceptado():
            # Un delta recibido durante la espera puede volver obsoleto el reporte enviado.
            if dispositivo.configuracion_enviada != (dispositivo.modo_operacion, dispositivo.autocierre):
                enviar(f"{dispositivo.shadow}/update", dispositivo.reporte())
            return dispositivo.reporte_aceptado
        esperar_hasta(reporte_vigente_aceptado, "Aceptacion del reporte de Shadow")
        evento = dispositivo.lectura()
        publicacion = enviar(dispositivo.eventos, evento)
        esperar_hasta(publicacion.is_published, "PUBACK de telemetría")
        return {
            "nombreObjeto": configuracion["nombreObjeto"], "shadowAceptado": True,
            "eventoConfirmadoIntermediario": True, "idEvento": evento["idEvento"],
            "modoOperacion": dispositivo.modo_operacion, "segundosAutocierre": dispositivo.autocierre,
        }
    finally:
        cliente.disconnect()


def principal():
    analizador = argparse.ArgumentParser(description=__doc__)
    analizador.add_argument("configuracion", type=Path)
    analizador.add_argument("--permitir-aws-aislado", action="store_true",
                        help="Permitir escrituras en un proyecto AWS de pruebas aprovisionado por separado")
    argumentos = analizador.parse_args()
    try:
        configuracion = json.loads(argumentos.configuracion.read_text(encoding="utf-8-sig"))
        resultado = ejecutar_sondeo(configuracion, permitir_aws=argumentos.permitir_aws_aislado)
    except (ImportError, KeyError, ValueError, TypeError, OSError, RuntimeError) as error:
        analizador.exit(1, f"{error}\n")
    print(json.dumps(resultado))


if __name__ == "__main__":
    principal()
