import importlib.util
import sys
import types
import unittest
from decimal import Decimal
from unittest.mock import Mock, patch

from test_integracion_aws import RAIZ, ClientError


class ErrorConexion(Exception):
    pass


class CredencialesLaboratorio(unittest.TestCase):
    def setUp(self):
        self.tabla = Mock()
        sdk = types.ModuleType("boto3")
        sdk.resource = Mock()
        sdk.resource.return_value.Table.return_value = self.tabla
        config = types.ModuleType("botocore.config")
        config.Config = Mock()
        errores = types.ModuleType("botocore.exceptions")
        errores.BotoCoreError = ErrorConexion
        errores.ClientError = ClientError
        ruta = RAIZ / "aws/lambda/chapa-validar-credenciales/funcion_lambda.py"
        especificacion = importlib.util.spec_from_file_location("validador_laboratorio", ruta)
        self.modulo = importlib.util.module_from_spec(especificacion)
        with patch.dict(sys.modules, {"boto3": sdk, "botocore.config": config,
                                       "botocore.exceptions": errores}):
            especificacion.loader.exec_module(self.modulo)
        self.sdk = sdk

    def decidir(self):
        return self.modulo.atender_solicitud({"idCredencial": "credencial-demo-01"}, None)

    def test_activa_usa_solo_particion_laboratorio(self):
        self.tabla.get_item.return_value = {"Item": {"estadoCredencial": "activa"}}
        self.assertEqual(self.decidir(), {"autorizada": True, "motivo": "credencial_activa"})
        self.sdk.resource.return_value.Table.assert_called_once_with("CredencialesChapa")
        self.tabla.get_item.assert_called_once_with(
            Key={"nombreObjeto": "chapa-inteligente-9000", "idCredencial": "credencial-demo-01"},
            ConsistentRead=True,
        )

    def test_revocada_inexistente_y_vencida(self):
        casos = [
            ({"Item": {"estadoCredencial": "revocada"}}, "credencial_revocada"),
            ({}, "credencial_inexistente"),
            ({"Item": {"estadoCredencial": "activa", "venceEn": Decimal(1)}}, "credencial_vencida"),
        ]
        for respuesta, motivo in casos:
            with self.subTest(motivo=motivo):
                self.tabla.get_item.return_value = respuesta
                self.assertEqual(self.decidir(), {"autorizada": False, "motivo": motivo})

    def test_error_de_conexion_y_permiso(self):
        for error, motivo in ((ErrorConexion(), "error_conexion"),
                              (ClientError("AccessDeniedException"), "permiso_denegado")):
            with self.subTest(motivo=motivo):
                self.tabla.get_item.side_effect = error
                self.assertEqual(self.decidir(), {"autorizada": False, "motivo": motivo})

    def test_uid_y_destino_externo_no_se_consultan(self):
        for entrada in ({"idCredencial": "04aabbcc"}, {"idCredencial": "credencial-demo-01",
                                                      "nombreObjeto": "chapa-inteligente-01"}):
            self.assertFalse(self.modulo.atender_solicitud(entrada, None)["autorizada"])
        self.tabla.get_item.assert_not_called()

    def test_log_no_incluye_identificador(self):
        self.tabla.get_item.return_value = {}
        with self.assertLogs(self.modulo.REGISTRO) as registros:
            self.decidir()
        self.assertIn("laboratorio_rfid", registros.output[0])
        self.assertNotIn("credencial-demo-01", registros.output[0])
