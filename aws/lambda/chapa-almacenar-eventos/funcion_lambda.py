"""Valida mensajes de la regla IoT y almacena cada evento del dispositivo como máximo una vez."""
import json
import logging
import os
import re
from datetime import datetime, timezone
from functools import lru_cache

import boto3
from botocore.exceptions import ClientError

REGISTRO = logging.getLogger(__name__)
NOMBRE_OBJETO = re.compile(r"[A-Za-z0-9:_-]{1,128}")
ID_EVENTO = re.compile(r"([1-9][0-9]{12})#([a-f0-9]{32})")
MARCA_TIEMPO_MAXIMA_MS = 4_102_444_800_000  # 2100-01-01 UTC
TOLERANCIA_RELOJ_MS = 5_000
CAMPOS_ENUMERADOS = {
    "tipoEvento": {"acceso", "desbloqueo", "bloqueo", "puerta", "sensor",
             "modo", "autocierre", "lectura", "solicitud"},
    "origen": {"rfid", "voz", "borde", "nube"},
    "resultado": {"ejecutado", "rechazado"},
    "estadoPuerta": {"abierta", "cerrada", "desconocido"},
    "estadoCerrojo": {"bloqueado", "desbloqueado", "desconocido"},
    "modoOperacion": {"manual", "automatico", "bloqueado"},
}
CAMPOS_TEXTO = {"motivo": 64, "idCredencial": 32}
CAMPOS_OBLIGATORIOS = {
    "lectura": ("estadoPuerta",),
    "puerta": ("estadoPuerta",),
    "bloqueo": ("estadoCerrojo",),
    "desbloqueo": ("estadoCerrojo",),
    "modo": ("modoOperacion",),
    "autocierre": ("segundosAutocierre",),
}
ESTADOS_CERROJO = {"bloqueo": "bloqueado", "desbloqueo": "desbloqueado"}


@lru_cache(maxsize=1)
def tabla_historial():
    return boto3.resource("dynamodb").Table(os.environ["TABLA_HISTORIAL"])


def retencion_segundos():
    dias = int(os.environ["RETENCION_DIAS"])
    if not 1 <= dias <= 3650:
        raise ValueError("RETENCION_DIAS fuera de rango")
    return dias * 86400


def validar_evento(evento):
    if not isinstance(evento, dict):
        return "se_requiere_objeto"
    objeto = evento.get("nombreObjeto")
    if not isinstance(objeto, str) or not NOMBRE_OBJETO.fullmatch(objeto):
        return "objeto_invalido"
    if objeto != os.environ["NOMBRE_OBJETO"]:
        return "objeto_no_permitido"
    if not all(campo in evento for campo in ("tipoEvento", "origen", "resultado")):
        return "falta_campo_obligatorio"
    if "simulado" in evento and evento["simulado"] is not False:
        return "simulacion_no_permitida"
    for campo, permitido in CAMPOS_ENUMERADOS.items():
        if campo in evento:
            valor = evento[campo]
            if not isinstance(valor, str) or valor not in permitido:
                return f"invalido_{campo}"
    for campo, limite in CAMPOS_TEXTO.items():
        if campo in evento and (not isinstance(evento[campo], str) or len(evento[campo]) > limite):
            return f"invalido_{campo}"
    for campo, limites in {"secuencia": (0, 2**32 - 1), "segundosAutocierre": (5, 120)}.items():
        if campo in evento and (type(evento[campo]) is not int or not limites[0] <= evento[campo] <= limites[1]):
            return f"invalido_{campo}"
    for campo in ("diferido", "sensoresDisponibles"):
        if campo in evento and type(evento[campo]) is not bool:
            return f"invalido_{campo}"

    tipo_evento = evento["tipoEvento"]
    if any(campo not in evento for campo in CAMPOS_OBLIGATORIOS.get(tipo_evento, ())):
        return "falta_campo_del_tipo"
    if tipo_evento in ESTADOS_CERROJO and (
        evento["estadoCerrojo"] != ESTADOS_CERROJO[tipo_evento] or evento["resultado"] != "ejecutado"
    ):
        return "evento_actuador_contradictorio"

    id_evento = evento.get("idEvento")
    coincidencia = ID_EVENTO.fullmatch(id_evento) if isinstance(id_evento, str) else None
    if not coincidencia:
        return "id_evento_invalido"
    ingreso = evento.get("marcaTiempoIngreso")
    if type(ingreso) is not int or not 0 <= ingreso < MARCA_TIEMPO_MAXIMA_MS:
        return "marca_tiempo_ingreso_invalida"
    ocurrido = int(coincidencia[1])
    if type(evento.get("marcaTiempo")) is not int or evento["marcaTiempo"] != ocurrido:
        return "marca_tiempo_ocurrencia_invalida"
    if ocurrido >= MARCA_TIEMPO_MAXIMA_MS or ocurrido > ingreso + TOLERANCIA_RELOJ_MS:
        return "marca_tiempo_ocurrencia_invalida"
    return None


def marca_tiempo_iso(marca_tiempo_ms):
    return datetime.fromtimestamp(marca_tiempo_ms / 1000, timezone.utc).isoformat(
        timespec="milliseconds"
    ).replace("+00:00", "Z")


def atender_solicitud(evento, contexto):
    error = validar_evento(evento)
    if error:
        REGISTRO.warning("Evento descartado: %s", error)
        return {"statusCode": 400, "body": json.dumps({"descartado": error})}

    id_evento = evento["idEvento"]
    ocurrido = int(id_evento.split("#", 1)[0])
    marca_tiempo = marca_tiempo_iso(ocurrido)
    clave_evento = f"{marca_tiempo}#{id_evento.split('#', 1)[1]}"
    elemento = {
        "nombreObjeto": evento["nombreObjeto"],
        "claveEvento": clave_evento,
        "idEvento": id_evento,
        "marcaTiempo": ocurrido,
        "marcaTiempoIngreso": evento["marcaTiempoIngreso"],
        "caducidad": evento["marcaTiempoIngreso"] // 1000 + retencion_segundos(),
    }
    for campo in (*CAMPOS_ENUMERADOS, *CAMPOS_TEXTO, "secuencia", "diferido", "segundosAutocierre", "sensoresDisponibles"):
        if campo in evento:
            elemento[campo] = evento[campo]

    try:
        tabla_historial().put_item(Item=elemento, ConditionExpression="attribute_not_exists(claveEvento)")
    except ClientError as error:
        if error.response["Error"]["Code"] != "ConditionalCheckFailedException":
            REGISTRO.error("Fallo de persistencia; se propaga para reintento: %s", error.response["Error"]["Code"])
            raise
        return {"statusCode": 200, "body": json.dumps({"claveEvento": clave_evento, "duplicado": True})}
    return {"statusCode": 200, "body": json.dumps({"claveEvento": clave_evento})}
