#pragma once
// El archivo local lo genera la herramienta offline; nunca contiene certificados.
#if __has_include("configuracion_recursos_aws.local.h")
#include "configuracion_recursos_aws.local.h"
#else
#include "../../../aws/configuracion/configuracion_recursos_aws.h"
#endif
