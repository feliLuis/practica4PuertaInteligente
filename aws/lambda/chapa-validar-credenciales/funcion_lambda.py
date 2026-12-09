"""Consulta una credencial ficticia con el rol de ejecución del laboratorio."""

import logging
import re
import time
from decimal import Decimal
from functools import lru_cache

import boto3
from botocore.config import Config
from botocore.exceptions import BotoCoreError, ClientError

REGISTRO = logging.getLogger(__name__)
REGISTRO.setLevel(logging.INFO)
OBJETO_LABORATORIO = "chapa-inteligente-9000"
CREDENCIAL_FICTICIA = re.compile(r"credencial-demo-[0-9]{2}")
ALIAS_TARJETAS_LABORATORIO = {"tarjeta-1", "tarjeta-2"}
TOPICO_RESPUESTA = "chapa/chapa-inteligente-01/rfid/respuesta"


@lru_cache(maxsize=1)
def tabla_credenciales():
    return boto3.resource(
        "dynamodb", region_name="us-east-2",
        config=Config(connect_timeout=2, read_timeout=2, retries={"total_max_attempts": 1}),
    ).Table("CredencialesChapa")


def responder(autorizada, motivo):
    REGISTRO.info("laboratorio_rfid autorizada=%s motivo=%s", autorizada, motivo)
    return {"autorizada": autorizada, "motivo": motivo}


def validar(evento):
    if not isinstance(evento, dict) or set(evento) != {"idCredencial"}:
        return responder(False, "solicitud_invalida")
    credencial = evento["idCredencial"]
    if not isinstance(credencial, str) or (
        credencial not in ALIAS_TARJETAS_LABORATORIO and not CREDENCIAL_FICTICIA.fullmatch(credencial)
    ):
        return responder(False, "credencial_no_ficticia")

    try:
        elemento = tabla_credenciales().get_item(
            Key={"nombreObjeto": OBJETO_LABORATORIO, "idCredencial": credencial},
            ConsistentRead=True,
        ).get("Item")
    except ClientError as error:
        codigo = error.response.get("Error", {}).get("Code")
        if codigo in {"AccessDenied", "AccessDeniedException"}:
            return responder(False, "permiso_denegado")
        return responder(False, "servicio_no_disponible")
    except BotoCoreError:
        return responder(False, "error_conexion")

    if elemento is None:
        return responder(False, "credencial_inexistente")
    estado = elemento.get("estadoCredencial")
    if estado == "revocada":
        return responder(False, "credencial_revocada")
    if estado != "activa":
        return responder(False, "registro_invalido")
    if "venceEn" in elemento:
        vencimiento = elemento["venceEn"]
        if (type(vencimiento) not in (int, Decimal)
                or isinstance(vencimiento, Decimal) and not vencimiento.is_finite()
                or vencimiento <= 0 or vencimiento % 1 != 0):
            return responder(False, "registro_invalido")
        if vencimiento <= time.time_ns() // 1_000_000:
            return responder(False, "credencial_vencida")
    return responder(True, "credencial_activa")


@lru_cache(maxsize=1)
def cliente_iot():
    return boto3.client("iot-data", region_name="us-east-2",
                        endpoint_url="https://aovl2kgt9c55m-ats.iot.us-east-2.amazonaws.com",
                        config=Config(connect_timeout=2, read_timeout=2,
                                      retries={"total_max_attempts": 1}))


def atender_solicitud(evento, contexto):
    if not isinstance(evento, dict) or set(evento) != {"idCredencial", "idSolicitud", "origenIoT"}:
        return validar(evento)
    identificador = evento["idSolicitud"]
    if (evento["origenIoT"] != "chapa-inteligente-01" or
            type(identificador) is not int or not 0 <= identificador < 2**32):
        return responder(False, "solicitud_invalida")
    decision = validar({"idCredencial": evento["idCredencial"]})
    cliente_iot().publish(topic=TOPICO_RESPUESTA, qos=1, retain=False,
                          payload=f"{identificador} {decision['motivo']}".encode("ascii"))
    REGISTRO.info("respuesta_rfid_publicada idSolicitud=%s", identificador)
    return decision
