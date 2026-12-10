"""Compila y ejecuta todas las pruebas del firmware con hardware simulado."""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys

REPOSITORIO = Path(__file__).resolve().parents[1]
COMPILACION = REPOSITORIO / ".pio" / "pruebas"


def buscar_compilador():
    if os.environ.get("CXX"):
        return shlex.split(os.environ["CXX"], posix=os.name != "nt")
    for nombre in ("g++", "clang++"):
        ruta = shutil.which(nombre)
        if ruta:
            return [ruta]
    zig = REPOSITORIO / ".pio" / "host-tools" / "ziglang" / ("zig.exe" if os.name == "nt" else "zig")
    if zig.is_file():
        return [str(zig), "c++"]
    raise SystemExit("No se encontro un compilador C++ de escritorio. Configura CXX con g++ o clang++, "
                     "o utiliza Zig portable como indica LEEME. No se ejecutaron pruebas.")


def principal():
    compilador_cpp = buscar_compilador()
    COMPILACION.mkdir(parents=True, exist_ok=True)
    entorno = os.environ.copy()
    # Conserva la cache del compilador de pruebas dentro del proyecto e ignorada por Git.
    entorno["ZIG_GLOBAL_CACHE_DIR"] = str(COMPILACION / "zig-cache")
    control = "programas_embebidos/esp32_control"
    sensores = "programas_embebidos/esp32_sensores"
    simulaciones = ["pruebas/dobles/Simulaciones.cpp"]
    protocolo = ["compartido/Protocolo/src/Protocolo.cpp"]
    comunes = simulaciones + protocolo
    logica = [f"{control}/src/ControladorCerradura.cpp", f"{control}/src/ListaCredenciales.cpp"]
    actuador = [f"{control}/src/ServoCerradura.cpp"]
    indicadores = [f"{control}/src/IndicadoresLocales.cpp"]
    lectores = [f"{sensores}/src/SensorPuerta.cpp", f"{sensores}/src/LectorRFID.cpp",
               f"{sensores}/src/EnlaceSerie.cpp", f"{sensores}/src/SensorSalida.cpp"]
    espera_heredada = ["-DESPERA_SENSOR_PRUEBA_MS=30000UL"]
    tareas = [("estabilidad", control, ["pruebas/pruebas_estabilidad.cpp"] + logica +
             [f"{control}/src/GestorEnlaceControl.cpp", f"{sensores}/src/GestorEnlaceSensores.cpp",
              "compartido/Protocolo/src/CanalConfiable.cpp"] + comunes, [f"-I{sensores}/include"]),
            ("control", control, ["pruebas/pruebas_control.cpp"] + logica + actuador + comunes, espera_heredada),
            ("indicadores", control, ["pruebas/pruebas_indicadores.cpp"] + indicadores + simulaciones, []),
            ("cache_autorizaciones", control, ["pruebas/pruebas_cache_autorizaciones.cpp",
             f"{control}/src/CacheAutorizacionesRFID.cpp"] + simulaciones, []),
            ("contenido_aws", control, ["pruebas/pruebas_contenido_aws.cpp",
             f"{control}/src/ContenidoTelemetriaAWS.cpp"] + simulaciones, []),
            ("protocolo", "compartido/Protocolo", ["pruebas/pruebas_protocolo.cpp"] + protocolo + simulaciones, []),
            ("enlace", control, ["pruebas/pruebas_enlace.cpp"] + logica +
             [f"{control}/src/GestorEnlaceControl.cpp", f"{sensores}/src/GestorEnlaceSensores.cpp",
              "compartido/Protocolo/src/CanalConfiable.cpp"] + comunes, [f"-I{sensores}/include"]),
            ("sensores_normal", sensores, ["pruebas/pruebas_sensores.cpp"] + lectores + comunes,
             ["-DDIAGNOSTICO_UID=0"]),
            ("sensores_diagnostico", sensores, ["pruebas/pruebas_sensores.cpp"] + lectores + comunes,
             ["-DDIAGNOSTICO_UID=1"])]
    for nombre, simulacion, calibracion in (("normal", 0, 0), ("simulacion", 1, 0), ("calibracion", 0, 1)):
        tareas.append(("consola_" + nombre, control, ["pruebas/pruebas_consola.cpp"] + logica +
                         indicadores + ([] if simulacion else actuador) + comunes,
                         [f"-DMODO_SIMULACION={simulacion}", f"-DMODO_CALIBRACION={calibracion}",
                          "-DPRUEBA_ANFITRION=1"] + espera_heredada))
    seleccion = set(sys.argv[1:])
    if seleccion:
        disponibles = {tarea[0] for tarea in tareas}
        if seleccion - disponibles:
            raise SystemExit("Pruebas desconocidas: " + ", ".join(sorted(seleccion - disponibles)))
        tareas = [tarea for tarea in tareas if tarea[0] in seleccion]
    print("Compilador:", " ".join(compilador_cpp), flush=True)
    subprocess.run(compilador_cpp + ["--version"], check=True, env=entorno)
    for nombre, proyecto, fuentes, indicadores in tareas:
        destino = COMPILACION / (nombre + (".exe" if os.name == "nt" else ""))
        comando = compilador_cpp + ["-std=c++11", "-Wall", "-Wextra", "-Werror",
                         "-Ipruebas/dobles", "-Ipruebas", f"-I{proyecto}/include",
                         "-Icompartido/Protocolo/src"] + indicadores + fuentes + ["-o", str(destino)]
        print("\nCompilando y ejecutando", nombre, flush=True)
        subprocess.run(comando, cwd=REPOSITORIO, env=entorno, check=True)
        subprocess.run([str(destino)], cwd=REPOSITORIO, env=entorno, check=True)
    print("\nLos binarios seleccionados aprobaron con hardware simulado.", flush=True)


if __name__ == "__main__":
    try:
        principal()
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
