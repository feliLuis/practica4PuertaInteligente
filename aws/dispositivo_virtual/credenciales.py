"""Demostración RFID de laboratorio con un cerrojo exclusivamente virtual."""

import argparse
import json
import re
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

CREDENCIAL_FICTICIA = re.compile(r"credencial-demo-[0-9]{2}")
TARJETAS = {"tarjeta-1", "tarjeta-2"}


def simular_credencial(credencial):
    if credencial not in TARJETAS and not CREDENCIAL_FICTICIA.fullmatch(credencial):
        return {"autorizada": False, "motivo": "credencial_no_ficticia", "movimientos": []}

    motivo_error = "respuesta_lambda_invalida"
    try:
        with TemporaryDirectory() as directorio:
            respuesta = Path(directorio) / "respuesta.json"
            resultado = subprocess.run([
                "aws", "lambda", "invoke",
                "--function-name", "chapa-validar-credenciales",
                "--profile", "puerta-inteligente", "--region", "us-east-2",
                "--cli-binary-format", "raw-in-base64-out",
                "--payload", json.dumps({"idCredencial": credencial}),
                "--output", "json", "--no-cli-pager", str(respuesta),
            ], capture_output=True, text=True, check=True, timeout=15)
            metadatos = json.loads(resultado.stdout)
            if isinstance(metadatos, dict) and metadatos.get("StatusCode") == 200:
                if metadatos.get("FunctionError"):
                    motivo_error = "error_lambda"
                else:
                    decision = json.loads(respuesta.read_text(encoding="utf-8"))
                    if (isinstance(decision, dict) and type(decision.get("autorizada")) is bool
                            and isinstance(decision.get("motivo"), str)
                            and decision["autorizada"] == (decision["motivo"] == "credencial_activa")):
                        return {**decision, "movimientos": (
                            ["apertura_simulada", "cierre_simulado"] if decision["autorizada"] else []
                        )}
    except (subprocess.SubprocessError, OSError):
        motivo_error = "error_comunicacion"
    except ValueError:
        pass
    return {"autorizada": False, "motivo": motivo_error, "movimientos": []}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("credenciales", nargs="+", metavar="ALIAS")
    argumentos = parser.parse_args()
    for id_credencial in argumentos.credenciales:
        print(json.dumps({"laboratorio_rfid": simular_credencial(id_credencial)}))
