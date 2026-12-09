#Puente entre el juego en C y MongoDB
#El juego lo ejecuta y le manda el usuario y la contrasena por la entrada estandar (nunca en la linea de comandos)
#python scripts/puente.py verificar           -> OK rol          o  ERROR mensaje
#python scripts/puente.py subir partida.json  -> OK puntos...    o  ERROR mensaje

import json
import os
import sys

#El juego lo corre desde su carpeta: nos movemos a la carpeta bda para que encuentre el .env y logs/
RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
os.chdir(RAIZ)
sys.path.insert(0, os.path.join(RAIZ, "src"))
import bd as osu


def main():
    usuario = sys.stdin.readline().strip()
    clave = sys.stdin.readline().rstrip("\r\n")
    if len(sys.argv) < 2:
        return "ERROR Falta la orden (verificar o subir)"

    try:
        cliente, bd, audios = osu.conectar()
    except Exception:
        return "ERROR No se pudo conectar a MongoDB"

    cuenta = osu.iniciar_sesion(bd, usuario, clave)
    if cuenta is None:
        return "ERROR Usuario o contrasena incorrectos"

    if sys.argv[1] == "verificar":
        return "OK " + cuenta["rol"]

    if sys.argv[1] == "subir" and len(sys.argv) == 3:
        try:
            with open(sys.argv[2], encoding="utf-8") as archivo:
                datos = json.load(archivo)
            if datos.get("modo") == "libre":
                jugador, partida = osu.leer_partida_libre(datos, bd)
            else:
                niveles_validos = [n["_id"] for n in bd.niveles.find()]
                jugador, partida = osu.leer_partida(datos, niveles_validos)
            if jugador != cuenta["usuario"]:
                return "ERROR La partida es de otro jugador"
            osu.registrar_partida(cliente, bd, cuenta["_id"], partida)
            osu.bitacora.info("Partida subida desde el juego: %s", usuario)
            return f"OK {partida['puntaje_total']} puntos, calificacion {partida['calificacion']}"
        except ValueError as error:
            return f"ERROR {error}"
        except (OSError, KeyError):
            return "ERROR El archivo de la partida no es valido"
        except Exception:
            return "ERROR MongoDB rechazo la partida"

    return "ERROR Orden desconocida"


print(main())
