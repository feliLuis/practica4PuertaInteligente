"""Pruebas locales del contrato. Se sustituyen todos los clientes AWS y la cerradura física."""
import copy
import importlib.util
import io
import json
import re
from pathlib import Path
import sys
import types
import unittest
from uuid import uuid4
from unittest.mock import patch

RAIZ = Path(__file__).resolve().parents[1]
CONFIGURACION = RAIZ / "aws" / "configuracion"
MODELO = RAIZ / "aws" / "alexa" / "modelo_interaccion" / "es-MX.json"
OBJETO = "chapa-inteligente-01"
OTRO_OBJETO = "chapa-inteligente-02"
AHORA = 1_795_550_000_000


class ClientError(Exception):
    def __init__(self, codigo):
        super().__init__(codigo)
        self.response = {"Error": {"Code": codigo}}


def leer_json(ruta):
    return json.loads(ruta.read_text(encoding="utf-8-sig"))


def aplicar_cambios_shadow(destino, cambios):
    for clave, valor in cambios.items():
        if valor is None:
            destino.pop(clave, None)
        elif isinstance(valor, dict):
            if not isinstance(destino.get(clave), dict):
                destino[clave] = {}
            aplicar_cambios_shadow(destino[clave], valor)
        else:
            destino[clave] = valor


def importar_manejador(nombre):
    ruta = RAIZ / "aws" / "lambda" / nombre / "funcion_lambda.py"
    especificacion = importlib.util.spec_from_file_location(nombre, ruta)
    modulo = importlib.util.module_from_spec(especificacion)
    especificacion.loader.exec_module(modulo)
    return modulo


class TablaHistorial:
    def __init__(self):
        self.elementos = {}
        self.error = None

    def put_item(self, *, Item, ConditionExpression):
        if self.error:
            raise self.error
        assert ConditionExpression == "attribute_not_exists(claveEvento)"
        clave = Item["nombreObjeto"], Item["claveEvento"]
        if clave in self.elementos:
            raise ClientError("ConditionalCheckFailedException")
        self.elementos[clave] = copy.deepcopy(Item)


class TablaVinculos:
    def __init__(self):
        self.elementos = {"usuario-1": {"idUsuario": "usuario-1", "nombreObjeto": OBJETO}}

    def get_item(self, *, Key, ConsistentRead):
        elemento = self.elementos.get(Key["idUsuario"])
        return {"Item": copy.deepcopy(elemento)} if elemento else {}

    def put_item(self, *, Item):
        self.elementos[Item["idUsuario"]] = copy.deepcopy(Item)

    def delete_item(self, *, Key):
        self.elementos.pop(Key["idUsuario"], None)


class NubeSimulada:
    def __init__(self):
        self.historial = TablaHistorial()
        self.vinculos = TablaVinculos()
        self.documentos = {
            nombre: {"version": 1, "state": {"desired": {}, "reported": {
                "estadoPuerta": "cerrada", "estadoCerrojo": "bloqueado",
                "modoOperacion": "automatico", "segundosAutocierre": 10, "marcaTiempo": AHORA, "sensoresDisponibles": True,
                "bancoRFID": {
                    "activo": True, "ultimoAlias": "tarjeta-2", "resultadoAutorizacion": "autorizada",
                    "posicionOrdenadaSG90": 0, "posicionMecanicaConfirmada": False,
                    "marcaTiempo": AHORA, "marcaTiempoServo": AHORA,
                },
            }}}
            for nombre in (OBJETO, OTRO_OBJETO)
        }
        self.actualizaciones = []
        self.forzar_conflicto = False

    def Table(self, nombre):
        return {"VinculacionesAlexa": self.vinculos, "HistorialChapa": self.historial}[nombre]

    def describe_endpoint(self, *, endpointType):
        assert endpointType == "iot:Data-ATS"
        return {"endpointAddress": "sinuso.invalid"}

    def describe_thing(self, *, thingName):
        if thingName not in self.documentos:
            raise ClientError("ResourceNotFoundException")
        return {"thingName": thingName}

    def get_thing_shadow(self, *, thingName):
        if thingName not in self.documentos:
            raise ClientError("ResourceNotFoundException")
        return {"payload": io.BytesIO(json.dumps(self.documentos[thingName]).encode())}

    def update_thing_shadow(self, *, thingName, payload):
        datos_actualizacion = json.loads(payload)
        documento = self.documentos[thingName]
        if self.forzar_conflicto or datos_actualizacion.get("version", documento["version"]) != documento["version"]:
            raise ClientError("ConflictException")
        for seccion, cambios in datos_actualizacion["state"].items():
            aplicar_cambios_shadow(documento["state"][seccion], cambios)
        documento["version"] += 1
        self.actualizaciones.append((thingName, datos_actualizacion))

    def ingerir(self, manejador, topico, mensaje, marca_tiempo=AHORA):
        sql = leer_json(CONFIGURACION / "regla-iot.propuesta.json")["sql"]
        seleccion, filtro_topico = sql.removeprefix("SELECT ").split(" FROM ")
        cabecera, nombre, cola_final = topico.split("/")
        assert filtro_topico == f"'chapa/{OBJETO}/eventos'" and nombre == OBJETO and (cabecera, cola_final) == ("chapa", "eventos")
        assert "topic(2) AS nombreObjeto" in seleccion and "timestamp() AS marcaTiempoIngreso" in seleccion
        campos = [campo for campo in seleccion.split(", ") if " AS " not in campo]
        datos = {clave: mensaje[clave] for clave in campos if clave in mensaje}
        return manejador({**datos, "nombreObjeto": nombre, "marcaTiempoIngreso": marca_tiempo}, None)


class CerraduraVirtual:
    """Modela el consumidor experimental del Shadow que repite la ruta PWM del banco."""
    def __init__(self, nube, manejador_historial):
        self.nube = nube
        self.manejador_historial = manejador_historial
        self.movimientos = []
        self.confirmados = set()
        self.en_linea = True

    def reconciliar(self, ahora=AHORA):
        if not self.en_linea:
            return
        documento = self.nube.documentos[OBJETO]
        estado = documento["state"]
        desired = estado["desired"]
        estado_reportado = estado["reported"]
        banco = estado_reportado.get("bancoRFID", {})
        reporte = {"marcaTiempo": ahora}
        pendiente = desired.get("orden")
        if pendiente and pendiente["id"] not in self.confirmados:
            permitido = (ahora <= pendiente["venceEn"] and pendiente["accion"] == "desbloquear"
                         and estado_reportado["modoOperacion"] != "bloqueado"
                         and desired.get("modoOperacion") != "bloqueado")
            if permitido:
                self.movimientos.append(90)
                reporte["estadoCerrojo"] = "desbloqueado"
                banco["posicionOrdenadaSG90"] = 90
                banco["marcaTiempoServo"] = ahora
                self.nube.ingerir(self.manejador_historial, f"chapa/{OBJETO}/eventos", {
                    "idEvento": f"{ahora}#{uuid4().hex}", "marcaTiempo": ahora, "origen": "voz",
                    "resultado": "ejecutado", "tipoEvento": "desbloqueo", "estadoCerrojo": "desbloqueado",
                }, ahora)
            reporte["resultadoOrden"] = {
                "id": pendiente["id"], "resultado": "ejecutado" if permitido else "rechazado",
            }
            self.confirmados.add(pendiente["id"])
        self.nube.update_thing_shadow(thingName=OBJETO, payload=json.dumps({
            "version": documento["version"], "state": {"reported": reporte, "desired": {"orden": None}},
        }).encode())


class IntegracionLocal(unittest.TestCase):
    def setUp(self):
        entorno = patch.dict("os.environ", {
            "TABLA_HISTORIAL": "HistorialChapa", "TABLA_VINCULOS": "VinculacionesAlexa",
            "NOMBRE_OBJETO": OBJETO, "NUMERO_SERIE_OBJETO": "1", "RETENCION_DIAS": "30",
            "ENDPOINT_DATOS_IOT": "sinuso.invalid",
        })
        entorno.start()
        self.addCleanup(entorno.stop)
        self.nube = NubeSimulada()
        boto = types.ModuleType("boto3")
        boto.client = lambda *argumentos, **argumentos_nombrados: self.nube
        boto.resource = lambda *argumentos, **argumentos_nombrados: self.nube
        nucleo = types.ModuleType("botocore")
        excepciones = types.ModuleType("botocore.exceptions")
        excepciones.ClientError = ClientError
        excepciones.BotoCoreError = type("BotoCoreError", (Exception,), {})
        with patch.dict(sys.modules, {"boto3": boto, "botocore": nucleo, "botocore.exceptions": excepciones}):
            self.historial = importar_manejador("chapa-almacenar-eventos")
            self.alexa = importar_manejador("chapa-skill-alexa")
        self.alexa.ahora_ms = lambda: AHORA
        self.estado_reportado = self.nube.documentos[OBJETO]["state"]["reported"]
        self.desired = self.nube.documentos[OBJETO]["state"]["desired"]
        self.cerradura = CerraduraVirtual(self.nube, self.historial.atender_solicitud)

    def invocar(self, intencion, ranuras=None, usuario="usuario-1", id_solicitud="request-1"):
        resultado = self.alexa.atender_solicitud({
            "request": {"type": "IntentRequest", "requestId": id_solicitud,
                        "intent": {"name": intencion, "slots": ranuras or {}}},
            "context": {"System": {"user": {"userId": usuario}}},
        }, None)
        return resultado["response"]["outputSpeech"]["text"]

    def publicar(self, mensaje, marca_tiempo=AHORA):
        return self.nube.ingerir(self.historial.atender_solicitud, f"chapa/{OBJETO}/eventos", mensaje, marca_tiempo)

    def muestra(self, **sustituciones):
        datos = {"idEvento": f"{AHORA - 1}#{'a' * 32}", "tipoEvento": "lectura",
                 "origen": "borde", "resultado": "ejecutado", "estadoPuerta": "cerrada", **sustituciones}
        id_evento = datos["idEvento"]
        datos["marcaTiempo"] = int(id_evento[:13]) if isinstance(id_evento, str) and id_evento[:13].isdigit() else AHORA
        return datos

    @patch.dict("os.environ", {"ALEXA_USUARIO_AUTORIZADO": "usuario-1"})
    def test_consultas_alexa_exigen_identidad_y_vinculo(self):
        self.assertIn("no está autorizado", self.invocar("ConsultarPuerta", usuario="usuario-2"))
        self.assertIn("Reed", self.invocar("ConsultarPuerta"))
        self.assertIn("automático", self.invocar("ConsultarModo"))
        self.assertIn("10 segundos", self.invocar("ConsultarAutocierre"))
        self.assertIn("SG90", self.invocar("ConsultarServo"))
        self.assertIn("tarjeta-2", self.invocar("ConsultarTarjeta"))
        self.assertIn("Reed", self.invocar("ConsultarSensores"))
        self.nube.vinculos.elementos.clear()
        self.assertIn("vínculo autorizado", self.invocar("ConsultarPuerta"))
        self.assertIn("vínculo autorizado", self.invocar("DesbloquearCerrojo"))

    def test_modelo_coincide_con_manejadores_y_no_ofrece_acciones_ausentes(self):
        modelo = leer_json(MODELO)["interactionModel"]["languageModel"]
        self.assertEqual(modelo["invocationName"], "chapa inteligente")
        intenciones = {elemento["name"]: elemento for elemento in modelo["intents"]}
        self.assertEqual({nombre for nombre in intenciones if not nombre.startswith("AMAZON.")},
                         set(self.alexa.RANURAS_POR_INTENCION))
        self.assertEqual(modelo["types"], [])
        for intencion in modelo["intents"]:
            self.assertEqual(intencion.get("slots", []), [])
            for frase in intencion["samples"]:
                self.assertEqual(set(re.findall(r"\{([^{}]+)\}", frase)), set())
        for nombre in ("BloquearCerrojo", "CambiarModo", "CambiarAutocierre", "VincularObjeto", "DesvincularObjeto"):
            with self.subTest(intencion=nombre):
                self.assertIn("No entendí esa opción", self.invocar(nombre))
        self.assertFalse(self.nube.actualizaciones)



    def test_rechaza_usuario_sin_vinculo_y_evento_de_objeto_ajeno(self):
        self.assertIn("aún no tiene", self.invocar("ConsultarPuerta", usuario="usuario-2"))
        self.nube.vinculos.elementos["usuario-1"]["nombreObjeto"] = OTRO_OBJETO
        self.assertIn("vínculo autorizado", self.invocar("DesbloquearCerrojo"))
        self.assertFalse(self.nube.actualizaciones)
        evento = {**self.muestra(), "nombreObjeto": OTRO_OBJETO, "marcaTiempoIngreso": AHORA}
        self.assertEqual(self.historial.atender_solicitud(evento, None)["statusCode"], 400)
        self.assertFalse(self.nube.historial.elementos)
        with self.assertRaises(ValueError):
            self.alexa.actualizar_deseado(OTRO_OBJETO, {}, {"orden": {"accion": "desbloquear"}})

    def test_consultas_vigentes_y_cerrojo_desconocido(self):
        self.assertIn("cerrada", self.invocar("ConsultarPuerta"))
        self.assertIn("orden reportada fue bloquear", self.invocar("ConsultarCerrojo"))
        self.assertIn("No tengo confirmaci", self.invocar("ConsultarCerrojo"))
        self.assertIn("automático", self.invocar("ConsultarModo"))
        self.assertIn("10 segundos", self.invocar("ConsultarAutocierre"))
        self.estado_reportado["estadoCerrojo"] = "desconocido"
        self.assertIn("no tengo", self.invocar("ConsultarCerrojo"))

    def test_alexa_distingue_solicitud_pendiente_y_reporte_del_cerrojo(self):
        respuesta = self.invocar("DesbloquearCerrojo")
        self.assertIn("orden experimental de apertura", respuesta)
        self.assertIn("No confirmo ejecución", respuesta)
        self.assertEqual(self.estado_reportado["estadoCerrojo"], "bloqueado")
        respuesta = self.invocar("ConsultarCerrojo")
        self.assertIn("orden reportada fue bloquear", respuesta)
        self.assertIn("solicitud de desbloquear", respuesta)
        self.assertIn("pendiente de confirmación", respuesta)
        self.estado_reportado["resultadoOrden"] = {"id": "request-1", "resultado": "rechazado"}
        self.assertIn("rechazó esa solicitud", self.invocar("ConsultarCerrojo"))
        self.estado_reportado["resultadoOrden"] = {"id": "request-1", "resultado": "ejecutado"}
        self.assertIn("no confirma movimiento físico", self.invocar("ConsultarCerrojo"))
        self.estado_reportado["resultadoOrden"] = {"id": "otra-solicitud", "resultado": "ejecutado"}
        self.desired["orden"]["venceEn"] = AHORA - 1
        self.assertIn("venció", self.invocar("ConsultarCerrojo"))

    def test_consultas_de_tarjeta_y_servo_usan_marcas_temporales_distintas(self):
        banco = self.estado_reportado["bancoRFID"]
        banco["marcaTiempo"] = AHORA + 6_000
        banco["marcaTiempoServo"] = AHORA
        self.assertIn("0 grados", self.invocar("ConsultarServo"))
        self.assertIn("no tengo una lectura", self.invocar("ConsultarTarjeta"))
        banco["marcaTiempo"] = AHORA
        banco["marcaTiempoServo"] = AHORA + 6_000
        self.assertIn("tarjeta-2", self.invocar("ConsultarTarjeta"))
        self.assertIn("no tengo una posición", self.invocar("ConsultarServo"))

    def test_shadow_tras_arranque_sin_lectura_rfid_cumple_contrato_banco(self):
        banco = self.estado_reportado["bancoRFID"]
        banco.clear()
        banco.update({
            "ultimoAlias": "tarjeta-1",
            "resultadoAutorizacion": "autorizada",
            "posicionOrdenadaSG90": 90,
            "posicionMecanicaConfirmada": False,
            "marcaTiempo": AHORA,
            "marcaTiempoServo": AHORA,
        })
        self.assertIn("No tengo un estado reciente del banco", self.invocar("DesbloquearCerrojo"))
        self.assertFalse(self.nube.actualizaciones)
        self.nube.update_thing_shadow(thingName=OBJETO, payload=json.dumps({
            "version": self.nube.documentos[OBJETO]["version"],
            "state": {"reported": {"bancoRFID": {
                "activo": True,
                "ultimoAlias": None,
                "resultadoAutorizacion": "sin_lectura",
                "posicionOrdenadaSG90": 0,
                "posicionMecanicaConfirmada": False,
                "marcaTiempo": None,
                "marcaTiempoServo": AHORA,
            }}},
        }).encode())
        self.assertEqual(banco, {
            "activo": True,
            "resultadoAutorizacion": "sin_lectura",
            "posicionOrdenadaSG90": 0,
            "posicionMecanicaConfirmada": False,
            "marcaTiempoServo": AHORA,
        })
        self.assertIn("0 grados", self.invocar("ConsultarServo"))
        self.assertIn("no tengo una lectura", self.invocar("ConsultarTarjeta"))
        self.assertIn("orden experimental de apertura", self.invocar("DesbloquearCerrojo"))

    def test_alexa_shadow_invalido_no_registra_apertura(self):
        self.nube.documentos[OBJETO]["state"]["reported"] = []
        self.assertIn("formato válido", self.invocar("DesbloquearCerrojo"))
        self.assertFalse(self.nube.actualizaciones)
        self.nube.documentos.pop(OBJETO)
        self.assertIn("estado reciente", self.invocar("DesbloquearCerrojo"))

    def test_alexa_rechaza_solicitudes_invalidas_y_maneja_intents_amazon(self):
        evento = {"request": {"type": "IntentRequest", "requestId": "peticion-demo",
                  "intent": {"name": "DesbloquearCerrojo", "slots": {}}},
                  "context": {"System": {"user": {"userId": "usuario-1"}}}}
        variantes = []
        for campo, valor in (("type", "PeticionDesconocida"), ("requestId", None)):
            variante = copy.deepcopy(evento)
            variante["request"][campo] = valor
            variantes.append(variante)
        variante = copy.deepcopy(evento)
        variante["context"]["System"]["user"]["userId"] = None
        variantes.append(variante)
        variante = copy.deepcopy(evento)
        variante["request"]["intent"]["slots"] = []
        variantes.append(variante)
        variante = copy.deepcopy(evento)
        variante.pop("context")
        variantes.append(variante)
        variantes.extend([None, []])
        with patch.object(self.nube, "get_thing_shadow", wraps=self.nube.get_thing_shadow) as consulta:
            for variante in variantes:
                respuesta = self.alexa.atender_solicitud(variante, None)
                self.assertIn("outputSpeech", respuesta["response"])
            consulta.assert_not_called()
        self.assertFalse(self.nube.actualizaciones)
        respuesta = self.alexa.atender_solicitud({"request": {"type": "IntentRequest", "intent": {"name": "AMAZON.NavigateHomeIntent"}}}, None)
        self.assertTrue(respuesta["response"]["shouldEndSession"])
        bienvenida = self.alexa.atender_solicitud({"request": {"type": "LaunchRequest"}}, None)
        self.assertIn("disponibilidad de sensores", bienvenida["response"]["outputSpeech"]["text"])
        ayuda = self.alexa.atender_solicitud({"request": {"type": "IntentRequest", "intent": {"name": "AMAZON.HelpIntent", "slots": {}}}}, None)
        self.assertIn("No puedo cerrar, cambiar modos", ayuda["response"]["outputSpeech"]["text"])

    def test_alexa_error_aws_no_anuncia_registro_confirmado(self):
        with patch.object(self.nube, "update_thing_shadow", side_effect=ClientError("ThrottlingException")):
            respuesta = self.invocar("DesbloquearCerrojo")
        self.assertIn("No pude confirmar", respuesta)
        self.assertFalse(self.nube.actualizaciones)

    def test_instantanea_antigua_futura_o_heredada_impide_movimiento(self):
        for marca in (None, AHORA - 60_001, AHORA + 5_001):
            with self.subTest(marca=marca):
                self.estado_reportado["marcaTiempo"] = marca
                self.assertIn("estado reciente", self.invocar("DesbloquearCerrojo"))
                self.assertIn("lectura reciente", self.invocar("ConsultarPuerta"))
        self.assertFalse(self.nube.actualizaciones)

    def test_modo_pendiente_contradictorio_rechaza_apertura(self):
        self.desired.update({"modoOperacion": "bloqueado", "estadoCerrojo": "desbloqueado"})
        self.assertIn("modo bloqueado", self.invocar("DesbloquearCerrojo"))
        self.assertFalse(self.nube.actualizaciones)
        self.cerradura.reconciliar()
        self.assertEqual(self.cerradura.movimientos, [])
        self.assertEqual(self.estado_reportado["modoOperacion"], "automatico")

    def test_conflicto_version_leida_no_es_exito(self):
        self.nube.forzar_conflicto = True
        self.assertIn("estado cambió", self.invocar("DesbloquearCerrojo"))
        self.assertFalse(self.nube.actualizaciones)

    def test_recorrido_voz_shadow_actuador_virtual_historial(self):
        self.assertIn("Envié", self.invocar("DesbloquearCerrojo"))
        self.assertIn("ya fue recibida", self.invocar("DesbloquearCerrojo"))
        self.assertEqual(self.cerradura.movimientos, [])
        self.desired["orden"]["venceEn"] = AHORA + 1000
        self.cerradura.reconciliar(AHORA + 1000)
        self.assertEqual(self.cerradura.movimientos, [90])
        self.assertEqual(self.estado_reportado["resultadoOrden"], {"id": "request-1", "resultado": "ejecutado"})
        self.assertNotIn("orden", self.desired)
        self.assertIn("orden reportada fue desbloquear", self.invocar("ConsultarCerrojo"))
        self.assertIn("ya tiene ordenada", self.invocar("DesbloquearCerrojo"))
        self.cerradura.reconciliar(AHORA + 2000)
        self.assertEqual(self.cerradura.movimientos, [90])
        historial = list(self.nube.historial.elementos.values())
        self.assertEqual([(fila["tipoEvento"], fila["origen"]) for fila in historial], [("desbloqueo", "voz")])

    def test_actuador_virtual_rechaza_orden_vencida(self):
        self.assertIn("Envié", self.invocar("DesbloquearCerrojo"))
        self.cerradura.reconciliar(AHORA + self.alexa.VIGENCIA_ORDEN_MS + 1)
        self.assertFalse(self.cerradura.movimientos)
        self.assertEqual(self.estado_reportado["resultadoOrden"]["resultado"], "rechazado")

    def test_contrato_telemetria_persiste_lecturas_y_origenes_distintos(self):
        muestras = [
            {"tipoEvento": "lectura", "estadoPuerta": "cerrada", "origen": "borde"},
            {"tipoEvento": "puerta", "estadoPuerta": "abierta", "origen": "borde",
             "resultado": "ejecutado", "estadoCerrojo": "desconocido",
             "modoOperacion": "automatico", "segundosAutocierre": 10,
             "sensoresDisponibles": True, "motivo": "puerta_abierta_prolongada"},
            {"tipoEvento": "acceso", "origen": "rfid", "idCredencial": "tarjeta-1"},
            {"tipoEvento": "acceso", "origen": "borde", "resultado": "ejecutado",
             "motivo": "salida_sensor"},
            {"tipoEvento": "desbloqueo", "origen": "rfid", "estadoCerrojo": "desbloqueado"},
            {"tipoEvento": "bloqueo", "origen": "borde", "estadoCerrojo": "bloqueado"},
        ]
        for indice, muestra in enumerate(muestras):
            contenido = self.muestra(idEvento=f"{AHORA - 10 + indice}#{'c' * 32}", **muestra)
            contenido["uid"] = "excluido-por-regla"
            self.assertEqual(self.publicar(contenido)["statusCode"], 200)
            self.assertTrue(json.loads(self.publicar(contenido, AHORA + 10)["body"])["duplicado"])
        filas = sorted(self.nube.historial.elementos.values(), key=lambda fila: fila["claveEvento"])
        self.assertEqual([(fila["tipoEvento"], fila["origen"]) for fila in filas],
                         [(muestra["tipoEvento"], muestra["origen"]) for muestra in muestras])
        evento_puerta = next(fila for fila in filas if fila["tipoEvento"] == "puerta")
        self.assertEqual((evento_puerta["resultado"], evento_puerta["estadoPuerta"],
                          evento_puerta["motivo"]),
                         ("ejecutado", "abierta", "puerta_abierta_prolongada"))
        evento_salida = next(fila for fila in filas if fila.get("motivo") == "salida_sensor")
        self.assertEqual((evento_salida["tipoEvento"], evento_salida["origen"],
                          evento_salida["resultado"]),
                         ("acceso", "borde", "ejecutado"))
        self.assertNotIn("idCredencial", evento_salida)
        self.assertTrue(all("uid" not in fila for fila in filas))

    def test_orden_pendiente_valida_solo_se_aplica_tras_reconexion_virtual(self):
        self.cerradura.en_linea = False
        self.assertIn("Envié", self.invocar("DesbloquearCerrojo"))
        self.cerradura.reconciliar(AHORA + 1000)
        self.assertIn("orden", self.desired)
        self.assertFalse(self.cerradura.movimientos)
        self.assertFalse(self.nube.historial.elementos)
        self.cerradura.en_linea = True
        self.cerradura.reconciliar(AHORA + 2000)
        self.assertNotIn("orden", self.desired)
        self.assertEqual(self.cerradura.movimientos, [90])
        self.assertEqual(self.estado_reportado["resultadoOrden"]["resultado"], "ejecutado")
        self.assertEqual(len(self.nube.historial.elementos), 1)

    def test_modo_bloqueado_precede_movimiento_pendiente(self):
        self.assertIn("Envié", self.invocar("DesbloquearCerrojo"))
        self.desired["modoOperacion"] = "bloqueado"
        self.cerradura.reconciliar(AHORA + 1000)
        self.assertEqual(self.estado_reportado["modoOperacion"], "automatico")
        self.assertEqual(self.estado_reportado["resultadoOrden"]["resultado"], "rechazado")
        self.assertNotIn("orden", self.desired)
        self.assertFalse(self.cerradura.movimientos)
        self.assertFalse(self.nube.historial.elementos)

    def test_politica_propuesta_coincide_con_topicos_dispositivo_y_shadow(self):
        politica = {entrada["Action"]: entrada["Resource"]
                  for entrada in leer_json(CONFIGURACION / "politica-iot.propuesta.json")["Statement"]}
        dispositivo = leer_json(CONFIGURACION / "dispositivo.ejemplo.json")
        prefijo = f"arn:aws:iot:{dispositivo['region']}:<ID_CUENTA>:"
        shadow = f"$aws/things/{dispositivo['nombreObjeto']}/shadow"
        self.assertEqual(politica["iot:Connect"], prefijo + f"client/{dispositivo['idCliente']}")
        self.assertEqual(set(politica["iot:Publish"]), {
            prefijo + f"topic/chapa/{OBJETO}/eventos",
            prefijo + f"topic/chapa/{OBJETO}/rfid/solicitud",
            prefijo + f"topic/{shadow}/get",
            prefijo + f"topic/{shadow}/update",
        })
        sufijos_respuesta = ("get/accepted", "get/rejected", "update/accepted",
                             "update/rejected", "update/delta")
        for accion, tipo_recurso in (("iot:Subscribe", "topicfilter"), ("iot:Receive", "topic")):
            esperados = {prefijo + f"{tipo_recurso}/{shadow}/{sufijo}" for sufijo in sufijos_respuesta}
            esperados.add(prefijo + f"{tipo_recurso}/chapa/{OBJETO}/rfid/respuesta")
            self.assertEqual(set(politica[accion]), esperados)

    def test_sondeo_virtual_utiliza_contratos_de_ambas_lambda(self):
        from aws.dispositivo_virtual.telemetria import DispositivoVirtual

        dispositivo = DispositivoVirtual(OBJETO, reloj=lambda: AHORA)
        documento = copy.deepcopy(self.nube.documentos[OBJETO])
        dispositivo.recibir(f"{dispositivo.shadow}/get/accepted", documento)
        self.nube.update_thing_shadow(thingName=OBJETO, payload=json.dumps(dispositivo.reporte()).encode())
        self.assertIn("automático", self.invocar("ConsultarModo"))
        self.assertIn("10 segundos", self.invocar("ConsultarAutocierre"))
        self.assertIn("no tengo", self.invocar("ConsultarCerrojo"))
        evento = dispositivo.lectura()
        self.assertEqual(self.publicar(evento)["statusCode"], 200)
        duplicado = self.publicar(evento, AHORA + 1000)
        self.assertTrue(json.loads(duplicado["body"])["duplicado"])
        fila, = self.nube.historial.elementos.values()
        self.assertEqual((fila["idEvento"], fila["tipoEvento"], fila["estadoPuerta"], fila["origen"]),
                         (evento["idEvento"], "lectura", "cerrada", "borde"))

    def test_historial_deduplica_entre_marcas_de_tiempo_regla(self):
        primero = self.publicar(self.muestra(thingName="otro", marca_tiempo=1))
        duplicado = self.publicar(self.muestra(), AHORA + 1000)
        self.assertEqual(primero["statusCode"], 200)
        self.assertTrue(json.loads(duplicado["body"])["duplicado"])
        elemento, = self.nube.historial.elementos.values()
        self.assertEqual(elemento["nombreObjeto"], OBJETO)
        self.assertNotEqual(elemento["marcaTiempo"], elemento["marcaTiempoIngreso"])
        self.assertEqual(elemento["marcaTiempoIngreso"], AHORA)
        self.assertEqual(elemento["caducidad"], AHORA // 1000 + 30 * 86400)

    def test_conserva_eventos_distintos_en_el_mismo_instante(self):
        self.publicar(self.muestra())
        self.publicar(self.muestra(idEvento=f"{AHORA - 1}#{'b' * 32}"))
        self.assertEqual(len(self.nube.historial.elementos), 2)

    def test_rechaza_eventos_invalidos_antes_de_escribir(self):
        for mensaje in (self.muestra(tipoEvento=[]), self.muestra(origen={}), self.muestra(secuencia=True),
                        self.muestra(diferido="false"), self.muestra(segundosAutocierre=121),
                        self.muestra(idEvento="invalido"), self.muestra(simulado=True),
                        self.muestra(tipoEvento="bloqueo", estadoCerrojo="desbloqueado"),
                        {clave: valor for clave, valor in self.muestra().items() if clave != "estadoPuerta"}):
            with self.subTest(mensaje=mensaje):
                self.assertEqual(self.publicar(mensaje)["statusCode"], 400)
        self.assertFalse(self.nube.historial.elementos)

    def test_propaga_fallo_almacenamiento_reintentable(self):
        self.nube.historial.error = ClientError("ThrottlingException")
        with self.assertRaisesRegex(ClientError, "ThrottlingException"):
            self.publicar(self.muestra())
        self.nube.historial.error = None
        self.assertEqual(self.publicar(self.muestra())["statusCode"], 200)


if __name__ == "__main__":
    unittest.main()
