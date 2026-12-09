"""Comprobaciones puntuales offline de las plantillas, sin clientes AWS."""
import copy
import json
from pathlib import Path
import unittest
from aws.configuracion.generar_plantillas import generar

BASE = Path(__file__).resolve().parents[1] / 'aws' / 'configuracion'


class ConfiguracionAWS(unittest.TestCase):
    def setUp(self):
        self.parametros = json.loads((BASE/'parametros.ejemplo.json').read_text(encoding='utf-8'))

    def test_politicas_acotan_objeto_tablas_e_invocacion(self):
        archivos = generar(self.parametros, ejemplo=True)
        p = archivos['politica-iot.solo-telemetria.propuesta.json']['Statement']
        self.assertEqual([s['Action'] for s in p], ['iot:Connect', 'iot:Publish'])
        self.assertTrue(all('chapa-inteligente-01' in recurso for s in p
                            for recurso in ([s['Resource']] if isinstance(s['Resource'], str) else s['Resource'])))
        roles = archivos['roles-lambda.propuestos.json']
        alexa = roles[self.parametros['rolAlexa']]['Statement']
        self.assertNotIn('iot:DescribeEndpoint', json.dumps(alexa))
        self.assertEqual(alexa[1]['Resource'], 'arn:aws:iot:us-east-2:<ID_CUENTA>:thing/chapa-inteligente-01')
        condicion = roles[self.parametros['rolAlmacenamiento']]['Statement'][0]['Condition']
        self.assertEqual(condicion['ForAllValues:StringEquals']['dynamodb:LeadingKeys'], ['chapa-inteligente-01'])
        regla = archivos['regla-iot.propuesta.json']
        self.assertTrue(regla['sql'].endswith("FROM 'chapa/chapa-inteligente-01/eventos'"))
        self.assertIn('timestamp() AS marcaTiempoIngreso', regla['sql'])
        invocacion = archivos['permisos-invocacion.propuestos.json']['reglaIoT']
        self.assertTrue(invocacion['SourceArn'].endswith('rule/ReglaEventosChapa'))

    def test_parametros_completos_coherentes_con_lambda_y_ttl(self):
        p = copy.deepcopy(self.parametros)
        p.update(idCuenta='123456789012', endpointDatosIoT='ejemplo-ats.iot.us-east-2.amazonaws.com',
                 idHabilidadAlexa='amzn1.ask.skill.00000000-0000-0000-0000-000000000000')
        archivos = generar(p)
        funciones = archivos['funciones-lambda.propuestas.json']
        entorno = funciones['chapa-almacenar-eventos']['Environment']['Variables']
        self.assertEqual(entorno, {'NOMBRE_OBJETO': p['nombreObjeto'], 'TABLA_HISTORIAL': 'HistorialChapa', 'RETENCION_DIAS': '30'})
        self.assertEqual(funciones['chapa-skill-alexa']['Role'], 'arn:aws:iam::123456789012:role/RolSkillAlexaChapa')
        self.assertEqual(archivos['tablas-dynamodb.propuestas.json']['activarTTL']['TimeToLiveSpecification'],
                         {'Enabled': True, 'AttributeName': 'caducidad'})
        self.assertIn('mqtts://ejemplo-ats.iot.us-east-2.amazonaws.com:8883', archivos['configuracion_recursos_aws.h'])

    def test_rechaza_comodines_destino_incoherente_y_parametros_incompletos(self):
        with self.assertRaises(ValueError):
            generar(self.parametros)
        for campo, valor in [('nombreObjeto', 'chapa-inteligente-*'), ('reglaIoT', 'regla/#'),
                             ('endpointDatosIoT', 'ejemplo-ats.iot.us-west-2.amazonaws.com'),
                             ('canalEspNow', True), ('puertoMQTT', 1883)]:
            p = {**self.parametros, campo: valor}
            with self.subTest(campo=campo), self.assertRaises(ValueError):
                generar(p, ejemplo=True)


if __name__ == '__main__':
    unittest.main()
