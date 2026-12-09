"""Verifica la telemetría virtual con el código real de Lambda y TLS mutuo local."""
from contextlib import suppress
import importlib.util
import json
import os
from pathlib import Path
import queue
import shutil
import socket
import ssl
import struct
import subprocess
import tempfile
import threading
import unittest

if __package__:
    from .test_integracion_aws import AHORA, RAIZ
else:
    from test_integracion_aws import AHORA, RAIZ

ESPECIFICACION = importlib.util.spec_from_file_location("telemetria", RAIZ / "aws/dispositivo_virtual/telemetria.py")
telemetria = importlib.util.module_from_spec(ESPECIFICACION)
ESPECIFICACION.loader.exec_module(telemetria)
OBJETO = "chapa-inteligente-9001"


def leer_paquete(canal):
    def leer(tamano):
        datos = bytearray()
        while len(datos) < tamano:
            parte = canal.recv(tamano - len(datos))
            if not parte:
                raise EOFError("El par MQTT cerro la conexión")
            datos.extend(parte)
        return bytes(datos)

    cabecera = leer(1)[0]
    tamano = 0
    for factor in (1, 128, 16384, 2097152):
        digito = leer(1)[0]
        tamano += (digito & 127) * factor
        if digito < 128:
            return cabecera, leer(tamano)
    raise ValueError("Longitud de paquete MQTT invalida")


def enviar_paquete(canal, cabecera, cuerpo):
    restante = len(cuerpo)
    longitud = bytearray()
    while restante >= 128:
        longitud.append((restante % 128) | 128)
        restante //= 128
    longitud.append(restante)
    canal.sendall(bytes([cabecera]) + longitud + cuerpo)


def enviar_mensaje(canal, topico, documento):
    nombre = topico.encode()
    cuerpo = struct.pack("!H", len(nombre)) + nombre + json.dumps(documento).encode()
    enviar_paquete(canal, 0x30, cuerpo)


def intermediario(escucha, contexto, recibidos):
    """Simula los cinco topicos de respuesta MQTT utilizados por el sondeo."""
    try:
        transporte, _ = escucha.accept()
        transporte.settimeout(8)
        with transporte, contexto.wrap_socket(transporte, server_side=True) as canal:
            cabecera, cuerpo = leer_paquete(canal)
            assert cabecera == 0x10 and cuerpo.endswith(OBJETO.encode())
            enviar_paquete(canal, 0x20, b"\x00\x00")
            cabecera, cuerpo = leer_paquete(canal)
            assert cabecera == 0x82
            suscripciones = cuerpo[2:]
            prefijo = f"$aws/things/{OBJETO}/shadow"
            topicos = []
            while suscripciones:
                tamano, = struct.unpack("!H", suscripciones[:2])
                topicos.append(suscripciones[2:2 + tamano].decode())
                suscripciones = suscripciones[3 + tamano:]
            assert set(topicos) == {f"{prefijo}/{topico}" for topico in telemetria.RESPUESTAS}
            enviar_paquete(canal, 0x90, cuerpo[:2] + bytes([1] * len(topicos)))
            for operacion in ("get", "update", "eventos"):
                cabecera, cuerpo = leer_paquete(canal)
                assert cabecera == 0x32
                tamano, = struct.unpack("!H", cuerpo[:2])
                topico = cuerpo[2:2 + tamano].decode()
                id_paquete = cuerpo[2 + tamano:4 + tamano]
                contenido = cuerpo[4 + tamano:]
                enviar_paquete(canal, 0x40, id_paquete)
                if operacion == "get":
                    assert topico == f"{prefijo}/get" and contenido == b""
                    enviar_mensaje(canal, f"{prefijo}/update/delta", {
                        "version": 4, "state": {"modoOperacion": "manual", "segundosAutocierre": 21}
                    })
                    enviar_mensaje(canal, f"{prefijo}/get/accepted", {
                        "version": 3, "state": {"desired": {"modoOperacion": "automatico", "segundosAutocierre": 10}},
                    })
                elif operacion == "update":
                    assert topico == f"{prefijo}/update"
                    datos = json.loads(contenido)
                    recibidos.put(("shadow", datos))
                    enviar_mensaje(canal, f"{prefijo}/update/accepted", {"clientToken": datos["clientToken"]})
                else:
                    assert topico == f"chapa/{OBJETO}/eventos"
                    recibidos.put(("event", json.loads(contenido)))
            with suppress(EOFError, OSError):
                leer_paquete(canal)
    except Exception as error:
        recibidos.put(("error", error))


def crear_certificados_prueba(openssl, carpeta):
    def invocar(*argumentos):
        subprocess.run([openssl, *argumentos], cwd=carpeta, check=True, capture_output=True, timeout=15)

    invocar("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-days", "2",
           "-subj", "Local Probe CA=/CN=CA Sondeo Local=Local Probe CA", "-keyout", "ca.key", "-out", "ca.crt",
           "-addext", "basicConstraints=critical,CA:TRUE",
           "-addext", "keyUsage=critical,keyCertSign,cRLSign",
           "-addext", "subjectKeyIdentifier=hash")
    for nombre, extensiones in (("servidor", "subjectAltName=DNS:localhost,IP:127.0.0.1\nextendedKeyUsage=serverAuth"),
                             ("cliente", "extendedKeyUsage=clientAuth")):
        Path(carpeta, "extensiones-certificado.txt").write_text(
            "basicConstraints=critical,CA:FALSE\n"
            "keyUsage=critical,digitalSignature,keyEncipherment\n"
            "authorityKeyIdentifier=keyid\n" + extensiones, encoding="ascii"
        )
        invocar("req", "-newkey", "rsa:2048", "-nodes", "-subj", f"Local Probe CA=/CN=CA Sondeo Local={nombre}",
               "-keyout", f"{nombre}.key", "-out", f"{nombre}.csr")
        invocar("x509", "-req", "-in", f"{nombre}.csr", "-CA", "ca.crt", "-CAkey", "ca.key",
               "-CAcreateserial", "-days", "2", "-extfile", "extensiones-certificado.txt", "-out", f"{nombre}.crt")


class PruebasDispositivoVirtual(unittest.TestCase):
    def test_destino_exige_aislamiento_y_puerto_aws_valido(self):
        destino = {"nombreObjeto": OBJETO, "puntoConexion": "test-ats.iot.us-east-2.amazonaws.com", "puerto": 8883}
        with self.assertRaises(ValueError):
            telemetria.validar_destino(destino, False)
        telemetria.validar_destino(destino, True)
        for cambios in ({"nombreObjeto": "chapa-inteligente-01"}, {"puntoConexion": "example.com"}, {"puerto": 1883}):
            with self.subTest(cambios=cambios), self.assertRaises(ValueError):
                telemetria.validar_destino({**destino, **cambios}, True)

    def test_delta_solo_aplica_configuracion_valida_e_ignora_movimiento(self):
        dispositivo = telemetria.DispositivoVirtual(OBJETO, reloj=lambda: AHORA)
        dispositivo.recibir(f"{dispositivo.shadow}/get/accepted", {
            "version": 5,
            "state": {"desired": {"modoOperacion": "manual", "segundosAutocierre": 12}},
        })
        for version, estado in (
            (4, {"modoOperacion": "bloqueado", "segundosAutocierre": 20}),
            (6, {"modoOperacion": [], "segundosAutocierre": True, "orden": {"accion": "desbloquear"}}),
            (7, {"segundosAutocierre": 121, "estadoCerrojo": "desbloqueado"}),
        ):
            dispositivo.recibir(f"{dispositivo.shadow}/update/delta", {"version": version, "state": estado})
        reporte = dispositivo.reporte()["state"]
        self.assertEqual(reporte, {"reported": {
            "estadoPuerta": "cerrada", "estadoCerrojo": "desconocido", "sensoresDisponibles": True,
            "modoOperacion": "manual", "segundosAutocierre": 12, "marcaTiempo": AHORA,
        }})

    def test_reporte_solo_se_acepta_con_token_coincidente(self):
        dispositivo = telemetria.DispositivoVirtual(OBJETO)
        dispositivo.reporte()
        topico = f"{dispositivo.shadow}/update/accepted"
        dispositivo.recibir(topico, {"clientToken": "otro"})
        self.assertFalse(dispositivo.reporte_aceptado)
        dispositivo.recibir(topico, {"clientToken": dispositivo.identificador_reporte})
        self.assertTrue(dispositivo.reporte_aceptado)

    def test_recupera_reported_y_aplica_delta_posterior_al_get(self):
        dispositivo = telemetria.DispositivoVirtual(OBJETO)
        dispositivo.recibir(f"{dispositivo.shadow}/update/delta", {
            "version": 6, "state": {"segundosAutocierre": 25}})
        dispositivo.recibir(f"{dispositivo.shadow}/get/accepted", {
            "version": 5, "state": {
                "reported": {"modoOperacion": "manual", "segundosAutocierre": 15},
                "desired": {"modoOperacion": [], "segundosAutocierre": True}}})
        self.assertEqual((dispositivo.modo_operacion, dispositivo.autocierre), ("manual", 25))
        dispositivo.recibir(f"{dispositivo.shadow}/update/delta", {
            "version": 6, "state": {"modoOperacion": "bloqueado"}})
        self.assertEqual(dispositivo.modo_operacion, "manual")

    def test_confirmacion_anterior_no_confirma_reporte_nuevo(self):
        dispositivo = telemetria.DispositivoVirtual(OBJETO)
        anterior = dispositivo.reporte()["clientToken"]
        actual = dispositivo.reporte()["clientToken"]
        self.assertNotEqual(anterior, actual)
        dispositivo.recibir(f"{dispositivo.shadow}/update/accepted", {"clientToken": anterior})
        self.assertFalse(dispositivo.reporte_aceptado)
        dispositivo.recibir(f"{dispositivo.shadow}/update/accepted", {"clientToken": actual})
        self.assertTrue(dispositivo.reporte_aceptado)

    def test_delta_durante_reporte_requiere_nueva_confirmacion(self):
        dispositivo = telemetria.DispositivoVirtual(OBJETO)
        dispositivo.recibir(f"{dispositivo.shadow}/get/rejected", {"code": 404})
        token = dispositivo.reporte()["clientToken"]
        dispositivo.recibir(f"{dispositivo.shadow}/update/delta", {
            "version": 1, "state": {"segundosAutocierre": 30, "orden": {"accion": "desbloquear"}}})
        dispositivo.recibir(f"{dispositivo.shadow}/update/accepted", {"clientToken": token})
        self.assertFalse(dispositivo.reporte_aceptado)
        nuevo = dispositivo.reporte()
        self.assertEqual(nuevo["state"]["reported"]["estadoCerrojo"], "desconocido")
        dispositivo.recibir(f"{dispositivo.shadow}/update/accepted", {"clientToken": nuevo["clientToken"]})
        self.assertTrue(dispositivo.reporte_aceptado)

    def test_tls_mutuo_y_mqtt_local(self):
        if importlib.util.find_spec("paho") is None:
            self.skipTest("Instala paho-mqtt desde aws/dispositivo_virtual/requisitos.txt")
        openssl = os.environ.get("OPENSSL") or shutil.which("openssl")
        if not openssl:
            self.skipTest("Configura OPENSSL con un ejecutable de OpenSSL")
        with tempfile.TemporaryDirectory() as carpeta, socket.socket() as escucha:
            crear_certificados_prueba(openssl, carpeta)
            ruta = Path(carpeta)
            contexto = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            contexto.minimum_version = ssl.TLSVersion.TLSv1_2
            contexto.load_cert_chain(ruta / "servidor.crt", ruta / "servidor.key")
            contexto.load_verify_locations(ruta / "ca.crt")
            contexto.verify_mode = ssl.CERT_REQUIRED
            recibidos = queue.Queue()
            escucha.bind(("127.0.0.1", 0))
            escucha.listen()
            escucha.settimeout(8)
            hilo = threading.Thread(target=intermediario, args=(escucha, contexto, recibidos), daemon=True)
            hilo.start()
            try:
                resultado = telemetria.ejecutar_sondeo({
                    "nombreObjeto": OBJETO, "puntoConexion": "127.0.0.1", "puerto": escucha.getsockname()[1],
                    "archivoCA": str(ruta / "ca.crt"), "archivoCertificado": str(ruta / "cliente.crt"),
                    "archivoClavePrivada": str(ruta / "cliente.key"),
                })
            finally:
                hilo.join(timeout=10)
            self.assertFalse(hilo.is_alive(), "El intermediario local no finalizo")
            mensajes = {}
            while not recibidos.empty():
                nombre, valor = recibidos.get_nowait()
                if nombre == "error":
                    raise valor
                mensajes[nombre] = valor
            self.assertEqual(resultado["modoOperacion"], "manual")
            self.assertEqual(resultado["segundosAutocierre"], 21)
            self.assertTrue(resultado["shadowAceptado"] and resultado["eventoConfirmadoIntermediario"])
            self.assertEqual(mensajes["event"]["idEvento"], resultado["idEvento"])
            self.assertEqual(mensajes["shadow"]["state"]["reported"]["segundosAutocierre"], 21)
            self.assertNotIn("desired", mensajes["shadow"]["state"])
            self.assertEqual(mensajes["shadow"]["state"]["reported"]["estadoCerrojo"], "desconocido")
