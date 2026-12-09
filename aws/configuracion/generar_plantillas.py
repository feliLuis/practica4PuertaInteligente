"""Genera archivos locales para configuracion MANUAL. No importa SDK AWS ni usa red."""
import argparse
import json
from pathlib import Path
import re

BASE = Path(__file__).resolve().parent
CAMPOS = ("idCuenta", "nombreObjeto", "politicaIoT", "reglaIoT", "lambdaAlmacenamiento",
          "lambdaAlexa", "tablaHistorial", "tablaVinculaciones", "rolAlmacenamiento", "rolAlexa")
PROYECCION = ("idEvento, marcaTiempo, tipoEvento, origen, resultado, estadoPuerta, estadoCerrojo, "
              "modoOperacion, segundosAutocierre, sensoresDisponibles, motivo, idCredencial, secuencia, diferido, simulado")


def generar(p, ejemplo=False):
    if not isinstance(p, dict):
        raise ValueError("Los parametros deben ser un objeto JSON")
    for campo in CAMPOS:
        valor = p.get(campo)
        if not isinstance(valor, str) or not re.fullmatch(r"[A-Za-z0-9_-]{1,128}", valor):
            if not (ejemplo and campo == "idCuenta" and valor == "<ID_CUENTA>"):
                raise ValueError(f"Parametro invalido: {campo}")
    if not ejemplo and not re.fullmatch(r"[0-9]{12}", p["idCuenta"]):
        raise ValueError("idCuenta debe contener 12 digitos")
    for campo in ('lambdaAlmacenamiento', 'lambdaAlexa', 'rolAlmacenamiento', 'rolAlexa'):
        if len(p[campo]) > 64:
            raise ValueError(f"Nombre demasiado largo: {campo}")
    if not re.fullmatch(r'[A-Za-z0-9_]{1,128}', p['reglaIoT']):
        raise ValueError("reglaIoT solo admite letras, numeros y guion bajo")
    if any(len(p[campo]) < 3 for campo in ('tablaHistorial', 'tablaVinculaciones')):
        raise ValueError("Los nombres de tabla requieren al menos tres caracteres")
    if not isinstance(p.get('region'), str) or not re.fullmatch(r"[a-z]{2}-[a-z]+-[0-9]", p['region']):
        raise ValueError("Region invalida")
    for campo, minimo, maximo in [("numeroSerieObjeto", 1, 9999999999), ("retencionDias", 1, 3650),
                                 ("canalEspNow", 1, 13), ("puertoMQTT", 8883, 8883)]:
        if type(p.get(campo)) is not int or not minimo <= p[campo] <= maximo:
            raise ValueError(f"Parametro invalido: {campo}")
    endpoint = p.get("endpointDatosIoT", "")
    patron_endpoint = rf"[a-z0-9]+-ats\.iot\.{re.escape(p['region'])}\.amazonaws\.com"
    if not isinstance(endpoint, str) or (endpoint and not re.fullmatch(patron_endpoint, endpoint)) or (not ejemplo and not endpoint):
        raise ValueError("Completa el endpoint ATS de la misma region, sin esquema ni puerto")
    habilidad = p.get("idHabilidadAlexa", "")
    if not isinstance(habilidad, str) or not re.fullmatch(r"amzn1\.ask\.skill\.[A-Za-z0-9-]+", habilidad):
        if not (ejemplo and habilidad == "<ID_HABILIDAD_ALEXA>"):
            raise ValueError("Completa idHabilidadAlexa")
    if len({p['lambdaAlmacenamiento'], p['lambdaAlexa']}) != 2 or p['tablaHistorial'] == p['tablaVinculaciones']:
        raise ValueError("Las funciones y las tablas deben tener nombres diferentes")
    region, cuenta, objeto = p['region'], p['idCuenta'], p['nombreObjeto']
    def arn(servicio, recurso): return f"arn:aws:{servicio}:{region}:{cuenta}:{recurso}"
    cosa = arn('iot', f'thing/{objeto}')
    topico = f'chapa/{objeto}/eventos'
    shadow = f'$aws/things/{objeto}/shadow'
    def permiso(acciones, recursos, **extra):
        return dict(Effect='Allow', Action=acciones, Resource=recursos, **extra)
    def politica(sentencias): return dict(Version='2012-10-17', Statement=sentencias)
    telemetria = politica([
        permiso('iot:Connect', arn('iot', f'client/{objeto}')),
        permiso('iot:Publish', [arn('iot', f'topic/{topico}'), arn('iot', f'topic/{shadow}/update')])])
    # Perfil separado para el sondeo que ya consulta Shadow. No adjuntarlo a la placa fisica.
    consulta = json.loads(json.dumps(telemetria))
    consulta['Statement'][1]['Resource'].append(arn('iot', f'topic/{shadow}/get'))
    sufijos = ['get/accepted', 'get/rejected', 'update/accepted', 'update/rejected', 'update/delta']
    consulta['Statement'] += [permiso('iot:Subscribe', [arn('iot', f'topicfilter/{shadow}/{s}') for s in sufijos]),
                             permiso('iot:Receive', [arn('iot', f'topic/{shadow}/{s}') for s in sufijos])]
    confianza = dict(Version='2012-10-17', Statement=[dict(Effect='Allow', Principal={'Service': 'lambda.amazonaws.com'}, Action='sts:AssumeRole')])
    def registros(funcion):
        return permiso(['logs:CreateLogStream', 'logs:PutLogEvents'],
                       arn('logs', f'log-group:/aws/lambda/{funcion}:log-stream:*'))
    almacenamiento = politica([
        permiso('dynamodb:PutItem', arn('dynamodb', f"table/{p['tablaHistorial']}"),
                Condition={'ForAllValues:StringEquals': {'dynamodb:LeadingKeys': [objeto]}}),
        registros(p['lambdaAlmacenamiento'])])
    alexa = politica([
        permiso(['dynamodb:GetItem', 'dynamodb:PutItem', 'dynamodb:DeleteItem'], arn('dynamodb', f"table/{p['tablaVinculaciones']}")),
        permiso(['iot:DescribeThing', 'iot:GetThingShadow', 'iot:UpdateThingShadow'], cosa), registros(p['lambdaAlexa'])])
    roles = {'confianza': confianza, p['rolAlmacenamiento']: almacenamiento, p['rolAlexa']: alexa}
    funciones = {}
    for nombre, rol, extra in [(p['lambdaAlmacenamiento'], p['rolAlmacenamiento'],
                                {'TABLA_HISTORIAL': p['tablaHistorial'], 'RETENCION_DIAS': str(p['retencionDias'])}),
                               (p['lambdaAlexa'], p['rolAlexa'], {'TABLA_VINCULOS': p['tablaVinculaciones'],
                                'NUMERO_SERIE_OBJETO': str(p['numeroSerieObjeto']), 'ENDPOINT_DATOS_IOT': endpoint})]:
        funciones[nombre] = dict(FunctionName=nombre, Handler='funcion_lambda.atender_solicitud',
            Role=arn('iam', f'role/{rol}').replace(f':{region}:', '::'),
            Environment={'Variables': {'NOMBRE_OBJETO': objeto, **extra}})
    tablas = [dict(TableName=p['tablaHistorial'], BillingMode='PAY_PER_REQUEST',
                   AttributeDefinitions=[{'AttributeName': 'nombreObjeto', 'AttributeType': 'S'}, {'AttributeName': 'claveEvento', 'AttributeType': 'S'}],
                   KeySchema=[{'AttributeName': 'nombreObjeto', 'KeyType': 'HASH'}, {'AttributeName': 'claveEvento', 'KeyType': 'RANGE'}]),
              dict(TableName=p['tablaVinculaciones'], BillingMode='PAY_PER_REQUEST',
                   AttributeDefinitions=[{'AttributeName': 'idUsuario', 'AttributeType': 'S'}],
                   KeySchema=[{'AttributeName': 'idUsuario', 'KeyType': 'HASH'}])]
    regla = dict(ruleName=p['reglaIoT'], ruleDisabled=False, awsIotSqlVersion='2016-03-23',
        actions=[{'lambda': {'functionArn': arn('lambda', f"function:{p['lambdaAlmacenamiento']}")}}],
        sql=f"SELECT {PROYECCION}, topic(2) AS nombreObjeto, timestamp() AS marcaTiempoIngreso FROM '{topico}'")
    archivos = {
        'politica-iot.solo-telemetria.propuesta.json': telemetria,
        'politica-iot.propuesta.json': consulta,
        'regla-iot.propuesta.json': regla,
        'roles-lambda.propuestos.json': roles,
        'funciones-lambda.propuestas.json': funciones,
        'tablas-dynamodb.propuestas.json': {'crearTablas': tablas,
            'activarTTL': {'TableName': p['tablaHistorial'], 'TimeToLiveSpecification': {'Enabled': True, 'AttributeName': 'caducidad'}}},
        'permisos-invocacion.propuestos.json': {
            'reglaIoT': dict(FunctionName=p['lambdaAlmacenamiento'], StatementId='InvocacionReglaEventos',
                Action='lambda:InvokeFunction', Principal='iot.amazonaws.com', SourceAccount=cuenta,
                SourceArn=arn('iot', f"rule/{p['reglaIoT']}")),
            'habilidadAlexa': dict(FunctionName=p['lambdaAlexa'], StatementId='InvocacionSkillAlexa',
                Action='lambda:InvokeFunction', Principal='alexa-appkit.amazon.com', EventSourceToken=habilidad)},
        'errores-y-registros.propuestos.json': {
            'grupos': [{'logGroupName': f'/aws/lambda/{nombre}', 'retentionInDays': 30} for nombre in funciones],
            'invocacionAsincrona': {'FunctionName': p['lambdaAlmacenamiento'], 'MaximumRetryAttempts': 2, 'MaximumEventAgeInSeconds': 3600},
            'nota': 'Crear los grupos manualmente antes de invocar. Configurar alarmas de errores y throttling. Sin destino persistente de fallos, el agotamiento de reintentos puede perder eventos.'},
        'recursos.propuestos.json': {'region': region, 'thingName': objeto, 'policyName': p['politicaIoT'],
                                    'perfilPlaca': 'politica-iot.solo-telemetria.propuesta.json'},
        'dispositivo.ejemplo.json': dict(region=region, nombreObjeto=objeto, idCliente=objeto, puertoMQTT=p['puertoMQTT'],
            endpointDatosIoT=endpoint, ssidWifi='', claveWifi='', bssidPuntoAcceso='', canalEspNow=p['canalEspNow'],
            archivoCaRaiz='', archivoCertificado='', archivoClavePrivada='', segundosReporteShadow=30),
        'shadow-inicial.propuesto.json': {'state': {'reported': {'estadoPuerta': 'desconocido', 'estadoCerrojo': 'desconocido',
            'modoOperacion': 'automatico', 'segundosAutocierre': 10, 'sensoresDisponibles': False}}},
    }
    # No hay secretos en este encabezado: valores de identidad y destino unicamente.
    uri = f'mqtts://{endpoint}:{p["puertoMQTT"]}' if endpoint else ''
    archivos['configuracion_recursos_aws.h'] = ('#pragma once\nnamespace RecursosAWS {\n'
        f'constexpr char REGION[] = "{region}";\nconstexpr char NOMBRE_OBJETO[] = "{objeto}";\n'
        f'constexpr char URI_MQTT[] = "{uri}";\nconstexpr unsigned char CANAL_ESP_NOW = {p["canalEspNow"]};\n}}\n')
    return archivos


def principal():
    a = argparse.ArgumentParser(description=__doc__)
    a.add_argument('--parametros', type=Path, default=BASE/'parametros.local.json')
    a.add_argument('--salida', type=Path, default=BASE/'generado')
    a.add_argument('--ejemplo', action='store_true', help='Permite marcadores incompletos; nunca listo para uso real')
    args = a.parse_args()
    try:
        archivos = generar(json.loads(args.parametros.read_text(encoding='utf-8-sig')), args.ejemplo)
        args.salida.mkdir(parents=True, exist_ok=True)
        for nombre, valor in archivos.items():
            texto = valor if isinstance(valor, str) else json.dumps(valor, ensure_ascii=False, indent=2)+'\n'
            (args.salida/nombre).write_text(texto, encoding='utf-8')
    except (OSError, ValueError, KeyError) as error:
        a.exit(1, f'No se generaron plantillas completas: {error}\n')
    print(f'{len(archivos)} plantillas locales en {args.salida}. No se invoco AWS.')


if __name__ == '__main__':
    principal()
