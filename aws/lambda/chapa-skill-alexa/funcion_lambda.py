"""Atiende el modelo de interacción de Alexa en español mediante Device Shadow."""
import json
import logging
import os
import time
from functools import lru_cache

import boto3
from botocore.exceptions import BotoCoreError, ClientError

REGISTRO = logging.getLogger(__name__)
MODOS = {"manual", "automatico", "bloqueado"}
ESTADOS_CERROJO = {"bloqueado", "desbloqueado"}
ANTIGUEDAD_MAXIMA_INSTANTANEA_MS = 60_000
VIGENCIA_ORDEN_MS = 30_000
TOLERANCIA_RELOJ_MS = 5_000
RANURAS_POR_INTENCION = {
    "ConsultarPuerta": set(), "ConsultarCerrojo": set(), "ConsultarModo": set(),
    "ConsultarAutocierre": set(), "ConsultarServo": set(), "ConsultarTarjeta": set(),
    "ConsultarSensores": set(), "DesbloquearCerrojo": set(),
}


class SolicitudInvalida(ValueError):
    pass


class DatosShadowInvalidos(ValueError):
    pass


def objeto_json(valor, error):
    if not isinstance(valor, dict):
        raise error("Se requiere un objeto JSON")
    return valor


@lru_cache(maxsize=1)
def vinculos():
    return boto3.resource("dynamodb").Table(os.environ["TABLA_VINCULOS"])


@lru_cache(maxsize=1)
def cliente_shadow():
    punto_conexion = os.environ["ENDPOINT_DATOS_IOT"]
    if not punto_conexion:
        raise ValueError("ENDPOINT_DATOS_IOT obligatorio")
    return boto3.client("iot-data", endpoint_url=f"https://{punto_conexion}")


def ahora_ms():
    return time.time_ns() // 1_000_000


def responder(texto, terminar=False):
    respuesta = {"outputSpeech": {"type": "PlainText", "text": texto}, "shouldEndSession": terminar}
    if not terminar:
        respuesta["reprompt"] = {
            "outputSpeech": {"type": "PlainText", "text": "¿Qué más quieres hacer con tu chapa?"}
        }
    return {"version": "1.0", "response": respuesta}


def objeto_vinculado(id_usuario):
    elemento = vinculos().get_item(Key={"idUsuario": id_usuario}, ConsistentRead=True).get("Item")
    objeto = elemento.get("nombreObjeto") if elemento else None
    return objeto if objeto == os.environ["NOMBRE_OBJETO"] else None


def verificar_objeto(objeto):
    if objeto != os.environ["NOMBRE_OBJETO"]:
        raise ValueError("Objeto fuera del alcance configurado")


def cargar_shadow(objeto):
    verificar_objeto(objeto)
    try:
        respuesta = cliente_shadow().get_thing_shadow(thingName=objeto)
    except ClientError as error:
        if error.response["Error"]["Code"] == "ResourceNotFoundException":
            return {}
        raise
    try:
        contenido = json.loads(respuesta["payload"].read())
    except (json.JSONDecodeError, UnicodeDecodeError) as error:
        raise DatosShadowInvalidos("JSON Shadow invalido") from error
    documento = objeto_json(contenido, DatosShadowInvalidos)
    estado = objeto_json(documento.get("state", {}), DatosShadowInvalidos)
    for seccion in ("reported", "desired"):
        objeto_json(estado.get(seccion, {}), DatosShadowInvalidos)
    estado_deseado = estado.get("desired", {})
    orden = objeto_json(estado_deseado.get("orden", {}), DatosShadowInvalidos)
    if orden:
        if (not isinstance(orden.get("id"), str) or not orden["id"] or
                not isinstance(orden.get("accion"), str) or orden["accion"] not in {"bloquear", "desbloquear"} or
                type(orden.get("venceEn")) is not int):
            raise DatosShadowInvalidos("Orden solicitada invalida")
    objeto_json(estado.get("reported", {}).get("resultadoOrden", {}), DatosShadowInvalidos)
    banco = objeto_json(estado.get("reported", {}).get("bancoRFID", {}), DatosShadowInvalidos)
    if banco:
        posicion = banco.get("posicionOrdenadaSG90")
        if posicion is not None and (type(posicion) is not int or posicion not in (0, 90)):
            raise DatosShadowInvalidos("Posicion SG90 reportada invalida")
        for clave in ("ultimoAlias", "resultadoAutorizacion"):
            if clave in banco and not isinstance(banco[clave], str):
                raise DatosShadowInvalidos("Dato RFID reportado invalido")
        if "posicionMecanicaConfirmada" in banco and type(banco["posicionMecanicaConfirmada"]) is not bool:
            raise DatosShadowInvalidos("Confirmacion mecanica invalida")
        for clave in ("marcaTiempo", "marcaTiempoServo"):
            if clave in banco and type(banco[clave]) is not int:
                raise DatosShadowInvalidos("Marca temporal del banco invalida")
        if "activo" in banco and type(banco["activo"]) is not bool:
            raise DatosShadowInvalidos("Estado del banco invalido")
    if "version" in documento and (type(documento["version"]) is not int or documento["version"] < 0):
        raise DatosShadowInvalidos("Version invalida")
    return documento


def actualizar_deseado(objeto, documento, estado_deseado):
    verificar_objeto(objeto)
    actualizar = {"state": {"desired": estado_deseado}}
    version = documento.get("version")
    if version is not None:
        actualizar["version"] = version
    try:
        cliente_shadow().update_thing_shadow(thingName=objeto, payload=json.dumps(actualizar).encode())
    except ClientError as error:
        if error.response["Error"]["Code"] == "ConflictException":
            return False
        raise
    return True


def esta_vigente(estado_reportado, hora_actual):
    marca_tiempo = estado_reportado.get("marcaTiempo")
    return type(marca_tiempo) is int and -TOLERANCIA_RELOJ_MS <= hora_actual - marca_tiempo <= ANTIGUEDAD_MAXIMA_INSTANTANEA_MS


def marca_historica_valida(marca_tiempo, hora_actual):
    return type(marca_tiempo) is int and -TOLERANCIA_RELOJ_MS <= hora_actual - marca_tiempo


def describir_orden_pendiente(estado_deseado, estado_reportado, hora_actual, vigente):
    orden = objeto_json(estado_deseado.get("orden", {}), DatosShadowInvalidos)
    resultado = objeto_json(estado_reportado.get("resultadoOrden", {}), DatosShadowInvalidos)
    accion = orden.get("accion")
    identificador = orden.get("id")
    if not isinstance(accion, str) or accion not in {"bloquear", "desbloquear"} or not isinstance(identificador, str) or not identificador:
        return ""
    if vigente and resultado.get("id") == identificador:
        if resultado.get("resultado") == "rechazado":
            return " El dispositivo reportó que rechazó esa solicitud."
        if resultado.get("resultado") == "ejecutado":
            return " El dispositivo reportó el procesamiento de esa solicitud; eso no confirma movimiento físico."
    vencimiento = orden.get("venceEn")
    if type(vencimiento) is int and vencimiento < hora_actual:
        return f" La solicitud de {accion} venció sin un resultado reciente confirmado por el dispositivo."
    return f" Hay una solicitud de {accion} registrada, pendiente de confirmación del dispositivo."


def atender_intencion(nombre, ranuras, objeto, id_solicitud):
    documento = cargar_shadow(objeto)
    estado = documento.get("state", {})
    estado_reportado = estado.get("reported", {})
    estado_deseado = estado.get("desired", {})
    hora_actual = ahora_ms()
    vigente = esta_vigente(estado_reportado, hora_actual)
    puerta = estado_reportado.get("estadoPuerta")
    estado_cerrojo = estado_reportado.get("estadoCerrojo")
    modo_operacion = estado_reportado.get("modoOperacion")
    banco = estado_reportado.get("bancoRFID", {})

    if nombre == "ConsultarPuerta":
        if vigente and estado_reportado.get("sensoresDisponibles") is True and isinstance(puerta, str) and puerta in {"abierta", "cerrada"}:
            return responder(f"La última lectura válida del Reed indica que la puerta está {puerta}.")
        if vigente and estado_reportado.get("sensoresDisponibles") is False:
            return responder("El Reed no tiene una lectura válida reciente; no puedo decir si la puerta está abierta o cerrada.")
        return responder("Todavía no tengo una lectura reciente del Reed.")
    if nombre == "ConsultarCerrojo":
        pendiente = describir_orden_pendiente(estado_deseado, estado_reportado, hora_actual, vigente)
        if vigente and isinstance(estado_cerrojo, str) and estado_cerrojo in ESTADOS_CERROJO:
            accion = "bloquear" if estado_cerrojo == "bloqueado" else "desbloquear"
            return responder(f"La última orden reportada fue {accion}. No tengo confirmación física de la posición del cerrojo." + pendiente)
        return responder("Todavía no tengo un estado reciente de la chapa." + pendiente)
    if nombre == "ConsultarModo":
        if vigente and isinstance(modo_operacion, str) and modo_operacion in MODOS:
            pendiente = estado_deseado.get("modoOperacion")
            aviso = " Hay un cambio de modo solicitado, todavía sin reflejarse en el reporte." if isinstance(pendiente, str) and pendiente in MODOS and pendiente != modo_operacion else ""
            return responder(f"El último reporte indica modo {modo_operacion.replace('automatico', 'automático')}." + aviso)
        return responder("Todavía no tengo un modo reciente de la chapa.")
    if nombre == "ConsultarAutocierre":
        segundos = estado_reportado.get("segundosAutocierre")
        if vigente and type(segundos) is int and 5 <= segundos <= 120:
            pendiente = estado_deseado.get("segundosAutocierre")
            aviso = " Hay un intervalo solicitado, todavía sin reflejarse en el reporte." if type(pendiente) is int and 5 <= pendiente <= 120 and pendiente != segundos else ""
            return responder(f"El tiempo de autocierre reportado es de {segundos} segundos." + aviso)
        return responder("Todavía no tengo el tiempo de autocierre vigente.")
    if nombre == "ConsultarServo":
        posicion = banco.get("posicionOrdenadaSG90")
        marca_servo = banco.get("marcaTiempoServo", banco.get("marcaTiempo"))
        if marca_historica_valida(marca_servo, hora_actual) and posicion in (0, 90):
            return responder(f"La última posición ordenada del SG90 fue {posicion} grados. No hay confirmación mecánica de la posición física.")
        return responder("Todavía no tengo una posición ordenada válida reportada para el SG90.")
    if nombre == "ConsultarTarjeta":
        alias = banco.get("ultimoAlias")
        resultado = banco.get("resultadoAutorizacion")
        if not marca_historica_valida(banco.get("marcaTiempo"), hora_actual) or not isinstance(alias, str) or not alias:
            return responder("Todavía no tengo una lectura de tarjeta reportada.")
        if alias in {"sin_lectura", "desconocida"}:
            return responder("No hay una tarjeta identificada en el último reporte del lector.")
        if isinstance(resultado, str) and resultado in {"autorizada", "rechazada"}:
            return responder(f"La última tarjeta reportada fue {alias}, con resultado de autorización {resultado}. No implica movimiento físico.")
        return responder(f"La última tarjeta reportada fue {alias}.")
    if nombre == "ConsultarSensores":
        disponibles = estado_reportado.get("sensoresDisponibles")
        if not vigente or type(disponibles) is not bool:
            return responder("Todavía no tengo un reporte reciente de disponibilidad de sensores.")
        if disponibles:
            if isinstance(puerta, str) and puerta in {"abierta", "cerrada"}:
                return responder(f"Sí: hay una lectura Reed válida y reciente, y la puerta está {puerta}.")
            return responder("Sí: hay una lectura Reed válida y reciente, pero el estado de puerta es desconocido.")
        return responder("No: el último reporte no tiene una lectura Reed válida. Esto no indica fallo de WiFi, RFID ni servo.")

    if nombre == "DesbloquearCerrojo":
        if not vigente or not isinstance(modo_operacion, str) or modo_operacion not in MODOS or banco.get("activo") is not True:
            return responder("No tengo un estado reciente del banco experimental. Inténtalo cuando el ESP32 haya reportado.")
        if modo_operacion == "bloqueado" or estado_deseado.get("modoOperacion") == "bloqueado":
            return responder("No puedo abrir: la chapa está en modo bloqueado o tiene ese cambio pendiente.")
        marca_servo = banco.get("marcaTiempoServo", banco.get("marcaTiempo"))
        if banco.get("posicionOrdenadaSG90") == 90 and marca_historica_valida(marca_servo, hora_actual):
            return responder("El SG90 ya tiene ordenada la posición de 90 grados; no repetí la apertura.")
        solicitud_anterior = objeto_json(estado_deseado.get("orden", {}), DatosShadowInvalidos)
        ultimo_resultado = objeto_json(estado_reportado.get("resultadoOrden", {}), DatosShadowInvalidos)
        if id_solicitud and id_solicitud in (solicitud_anterior.get("id"), ultimo_resultado.get("id")):
            return responder("Esa solicitud ya fue recibida; no la registraré de nuevo. No implica que el movimiento físico se haya completado.")
        cambios = {"estadoCerrojo": None, "orden": {
            "id": id_solicitud, "accion": "desbloquear", "venceEn": hora_actual + VIGENCIA_ORDEN_MS,
        }}
        mensaje = ("Envié la orden experimental de apertura al SG90. No confirmo ejecución ni movimiento físico; "
                   "consulta la posición ordenada para ver lo que reporte el ESP32.")
    else:
        return responder("No entendí lo que quieres hacer con la chapa.")

    if not actualizar_deseado(objeto, documento, cambios):
        return responder("El estado cambió mientras procesaba tu solicitud. Vuelve a intentarlo.")
    return responder(mensaje)


def atender_solicitud(evento, contexto):
    try:
        evento = objeto_json(evento, SolicitudInvalida)
        solicitud = objeto_json(evento.get("request", {}), SolicitudInvalida)
        tipo_solicitud = solicitud.get("type")
        if tipo_solicitud == "SessionEndedRequest":
            return {"version": "1.0", "response": {}}
        if tipo_solicitud == "LaunchRequest":
            return responder("Bienvenido a chapa inteligente. Puedes pedir que abra experimentalmente el SG90 y consultar el Reed, la posición ordenada del servo, el modo, el autocierre, la última tarjeta y la disponibilidad de sensores. No hay cerradura física ni confirmación de movimiento.")
        if tipo_solicitud != "IntentRequest":
            return responder("Ese tipo de solicitud no está disponible. Pide ayuda para conocer las opciones.")

        intencion = objeto_json(solicitud.get("intent", {}), SolicitudInvalida)
        nombre = intencion.get("name")
        if not isinstance(nombre, str):
            raise SolicitudInvalida("Falta nombre de intencion")
        if nombre in {"AMAZON.StopIntent", "AMAZON.CancelIntent", "AMAZON.NavigateHomeIntent"}:
            return responder("Hasta luego.", terminar=True)
        if nombre in {"AMAZON.HelpIntent", "AMAZON.FallbackIntent"}:
            return responder("Puedes decir abre la chapa para ordenar la apertura experimental del SG90, o consultar el Reed, la posición ordenada del servo, el modo, el autocierre, la última tarjeta y la disponibilidad de sensores. No puedo cerrar, cambiar modos ni confirmar movimiento físico.")
        if nombre not in RANURAS_POR_INTENCION:
            return responder("No entendí esa opción. Puedes pedir ayuda.")
        ranuras = objeto_json(intencion.get("slots", {}), SolicitudInvalida)
        if not set(ranuras).issubset(RANURAS_POR_INTENCION[nombre]):
            raise SolicitudInvalida("Ranuras no esperadas")
        if any(not isinstance(ranura, dict) for ranura in ranuras.values()):
            raise SolicitudInvalida("Ranura mal formada")
        id_solicitud = solicitud.get("requestId")
        if not isinstance(id_solicitud, str) or not id_solicitud.strip():
            raise SolicitudInvalida("Falta identificador para correlacionar la solicitud")

        contexto_solicitud = objeto_json(evento.get("context", {}), SolicitudInvalida)
        sistema = objeto_json(contexto_solicitud.get("System", {}), SolicitudInvalida)
        usuario = objeto_json(sistema.get("user", {}), SolicitudInvalida)
        id_usuario = usuario.get("userId")
        if not isinstance(id_usuario, str) or not id_usuario.strip():
            raise SolicitudInvalida("Falta identidad del usuario")
        usuario_autorizado = os.environ.get("ALEXA_USUARIO_AUTORIZADO")
        if usuario_autorizado is not None and id_usuario != usuario_autorizado:
            return responder("Tu usuario no está autorizado para usar esta chapa.")
        objeto = objeto_vinculado(id_usuario)
        if not objeto:
            return responder("Tu usuario aún no tiene un vínculo autorizado con esta chapa.")
        return atender_intencion(nombre, ranuras, objeto, id_solicitud)
    except SolicitudInvalida:
        return responder("La solicitud no es válida o está incompleta. No registré cambios. Pide ayuda e inténtalo de nuevo.")
    except DatosShadowInvalidos:
        REGISTRO.warning("Datos Shadow invalidos; operacion detenida")
        return responder("La información del dispositivo no tiene un formato válido. No registré cambios.")
    except (ClientError, BotoCoreError, OSError) as error:
        codigo = error.response.get("Error", {}).get("Code", "desconocido") if isinstance(error, ClientError) else type(error).__name__
        REGISTRO.warning("No se pudo confirmar la operacion AWS: %s", codigo)
        return responder("No pude confirmar la operación con el servicio. Consulta el estado antes de repetir una solicitud.")
    except (KeyError, TypeError, ValueError, AttributeError) as error:
        REGISTRO.warning("Fallo la solicitud de Alexa: %s", type(error).__name__)
        return responder("Ocurrió un problema al procesar tu solicitud. Inténtalo de nuevo.")
