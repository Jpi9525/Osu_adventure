#Registrar partidas: la regla del puntaje y la transaccion que guarda la partida
#
#Lo usan dos programas: la pagina "Subir partida" de app.py y scripts/03_datos_prueba.py.
#Por eso vive en su propio archivo (si estuviera dentro de app.py, el script tendria que abrir Streamlit)

import re
from datetime import datetime

from pymongo.errors import DuplicateKeyError, OperationFailure, WriteError

# 1.- LA REGLA DEL PUNTAJE (la misma formula que el juego)
PUNTOS_PERFECTO = 300
PUNTOS_BIEN = 100
PATRON_USUARIO = re.compile(r"^[A-Za-z0-9_]{3,20}$")   #igual que el $jsonSchema de jugadores


class ErrorPartida(Exception):
    """Error con un mensaje que ya se le puede mostrar al usuario"""


def calcular_puntaje(perfectos, buenos):
    return perfectos * PUNTOS_PERFECTO + buenos * PUNTOS_BIEN


def calcular_precision(perfectos, buenos, fallos):
    #puntaje obtenido / puntaje maximo posible (todas perfectas) * 100
    notas = perfectos + buenos + fallos
    if notas == 0:
        return 0.0
    return round(calcular_puntaje(perfectos, buenos) * 100 / (notas * PUNTOS_PERFECTO), 2)


def calcular_calificacion(precision):
    if precision >= 95:
        return "S"
    if precision >= 90:
        return "A"
    if precision >= 80:
        return "B"
    if precision >= 70:
        return "C"
    return "D"


# 2.- REVISAR EL JSON DEL JUEGO
#No confiamos en los numeros calculados del archivo: el puntaje, la precision y la calificacion se
#vuelven a calcular aqui con los contadores (perfectos, buenos, fallos). Asi nadie puede editar el JSON
#y ponerse 999999 puntos
def preparar_partida(datos, niveles_validos):
    faltan = [c for c in ["jugador", "fecha", "modo", "resultado", "duracion_seg", "niveles"] if c not in datos]
    if faltan:
        raise ErrorPartida(f"Al archivo le faltan campos: {', '.join(faltan)}")
    if datos["modo"] != "historia":
        raise ErrorPartida("Por ahora solo se pueden subir partidas del modo historia")
    if not PATRON_USUARIO.match(str(datos["jugador"])):
        raise ErrorPartida("El nombre del jugador debe tener de 3 a 20 letras, numeros o _")
    if datos["resultado"] not in ("victoria", "derrota"):
        raise ErrorPartida("El resultado debe ser victoria o derrota")
    if not datos["niveles"]:
        raise ErrorPartida("La partida no tiene niveles")

    try:
        fecha = datetime.fromisoformat(datos["fecha"])
    except (TypeError, ValueError):
        raise ErrorPartida("La fecha no tiene el formato correcto (AAAA-MM-DDTHH:MM:SS)")

    niveles = []
    for n in datos["niveles"]:
        if n.get("nivel_id") not in niveles_validos:
            raise ErrorPartida(f"El nivel '{n.get('nivel_id')}' no existe en el catalogo")
        p, b, f = int(n["perfectos"]), int(n["buenos"]), int(n["fallos"])
        precision = calcular_precision(p, b, f)
        niveles.append({
            "nivel_id": n["nivel_id"], "perfectos": p, "buenos": b, "fallos": f,
            "puntaje": calcular_puntaje(p, b), "precision": precision,
            "calificacion": calcular_calificacion(precision),
            "tiempo_seg": float(n["tiempo_seg"]), "completado": bool(n["completado"]),
        })

    #Totales de la partida: la precision total se calcula con todas las notas de todos los niveles
    p = sum(n["perfectos"] for n in niveles)
    b = sum(n["buenos"] for n in niveles)
    f = sum(n["fallos"] for n in niveles)
    partida = {
        "fecha": fecha, "modo": "historia", "resultado": datos["resultado"],
        "duracion_seg": float(datos["duracion_seg"]),
        "puntaje_total": calcular_puntaje(p, b), "precision": calcular_precision(p, b, f),
        "niveles": niveles,
    }
    return str(datos["jugador"]), partida


# 3.- GUARDAR LA PARTIDA (TRANSACCION)
#Son 3 escrituras: crear al jugador (si es nuevo), insertar la partida y actualizar sus estadisticas.
#Van en una transaccion: si cualquiera falla, MongoDB deshace las otras (no queda una partida sin
#estadisticas ni un jugador a medias). Las transacciones necesitan el replica set
def registrar_partida(cliente, bd, usuario, partida):
    try:
        with cliente.start_session() as sesion:
            with sesion.start_transaction():
                #a) Buscar al jugador por su nombre; si no existe se crea con estadisticas en cero
                jugador = bd.jugadores.find_one({"usuario": usuario}, session=sesion)
                es_nuevo = jugador is None
                if es_nuevo:
                    jugador = {
                        "usuario": usuario, "fecha_registro": partida["fecha"],
                        "estadisticas": {"partidas": 0, "victorias": 0, "derrotas": 0, "mejor_puntaje": 0,
                                         "mejor_tiempo_seg": None, "tiempo_jugado_seg": 0.0},
                    }
                    jugador["_id"] = bd.jugadores.insert_one(jugador, session=sesion).inserted_id

                #b) La partida apunta al jugador por su _id (referencia)
                partida["jugador_id"] = jugador["_id"]
                partida_id = bd.partidas.insert_one(partida, session=sesion).inserted_id

                #c) Estadisticas: $inc suma, $max se queda con el mayor.
                #El mejor tiempo solo cuenta en victorias y empieza en null, por eso se calcula aqui
                gano = partida["resultado"] == "victoria"
                cambios = {
                    "$inc": {"estadisticas.partidas": 1,
                             "estadisticas.victorias" if gano else "estadisticas.derrotas": 1,
                             "estadisticas.tiempo_jugado_seg": partida["duracion_seg"]},
                    "$max": {"estadisticas.mejor_puntaje": partida["puntaje_total"]},
                }
                mejor = jugador["estadisticas"].get("mejor_tiempo_seg")
                if gano and (mejor is None or partida["duracion_seg"] < mejor):
                    cambios["$set"] = {"estadisticas.mejor_tiempo_seg": partida["duracion_seg"]}
                bd.jugadores.update_one({"_id": jugador["_id"]}, cambios, session=sesion)
                #Al salir del with sin errores se hace el commit; si hubo una excepcion, el abort
    except DuplicateKeyError:
        raise ErrorPartida("Otro registro creo a ese jugador al mismo tiempo. Intenta de nuevo.")
    except WriteError as e:
        if e.code == 121:
            raise ErrorPartida("MongoDB rechazo la partida: no cumple la validacion ($jsonSchema)")
        raise ErrorPartida(f"MongoDB rechazo la partida (codigo {e.code})")
    except OperationFailure as e:
        if e.code == 13:
            raise ErrorPartida("Tu usuario no tiene permiso para guardar partidas")
        raise ErrorPartida(f"Error de MongoDB (codigo {e.code}): {e}")

    return partida_id, es_nuevo
