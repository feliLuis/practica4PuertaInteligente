import json
from pathlib import Path
import subprocess
from types import SimpleNamespace
import unittest
from unittest.mock import patch

from aws.dispositivo_virtual.credenciales import simular_credencial


class DemostradorCredenciales(unittest.TestCase):
    @patch("aws.dispositivo_virtual.credenciales.subprocess.run")
    def test_fallos_de_comunicacion_impiden_movimiento(self, invocar):
        for error in (subprocess.TimeoutExpired("aws", 15),
                      subprocess.CalledProcessError(1, "aws"), FileNotFoundError()):
            with self.subTest(error=type(error)):
                invocar.side_effect = error
                self.assertEqual(simular_credencial("credencial-demo-01"), {
                    "autorizada": False, "motivo": "error_comunicacion", "movimientos": [],
                })

    @patch("aws.dispositivo_virtual.credenciales.subprocess.run")
    def test_error_de_funcion_impide_movimiento(self, invocar):
        invocar.return_value = SimpleNamespace(stdout='{"StatusCode":200,"FunctionError":"Unhandled"}')
        self.assertEqual(simular_credencial("credencial-demo-01")["movimientos"], [])

    @patch("aws.dispositivo_virtual.credenciales.subprocess.run")
    def test_respuesta_contradictoria_impide_movimiento(self, invocar):
        def respuesta(argumentos, **opciones):
            Path(argumentos[-1]).write_text(json.dumps({
                "autorizada": True, "motivo": "credencial_revocada",
            }), encoding="utf-8")
            return SimpleNamespace(stdout='{"StatusCode":200}')

        invocar.side_effect = respuesta
        self.assertEqual(simular_credencial("credencial-demo-01"), {
            "autorizada": False, "motivo": "respuesta_lambda_invalida", "movimientos": [],
        })

    @patch("aws.dispositivo_virtual.credenciales.subprocess.run")
    def test_uid_fisico_no_sale_del_equipo(self, invocar):
        self.assertFalse(simular_credencial("04aabbcc")["autorizada"])
        invocar.assert_not_called()
