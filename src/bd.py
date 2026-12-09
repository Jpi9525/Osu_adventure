#Todo lo que habla con MongoDB: conexion, cuentas, partidas y mapas

import hashlib
import hmac
import io
import logging
import os
import random
import re
import zipfile
from datetime import datetime

from bson import ObjectId
from bson.errors import InvalidId
from dotenv import load_dotenv
from gridfs import GridFSBucket
from pymongo import MongoClient
from pymongo.errors import DuplicateKeyError, WriteError

load_dotenv()
NOMBRE_BD = os.getenv("MONGO_DB", "osu_adventure")

ROLES = ["jugador", "creador", "superadmin"]
PUNTOS_PERFECTO = 300
PUNTOS_BIEN = 100

#Area de ritmo del juego (igual que en el $jsonSchema de mapas)
X_MIN, X_MAX, Y_MIN, Y_MAX = 555, 1105, 175, 545

#Bitacora (nunca se guardan contrasenas)
os.makedirs("logs", exist_ok=True)
logging.basicConfig(filename="logs/app.log", level=logging.INFO, encoding="utf-8",
                    format="%(asctime)s [%(levelname)s] %(message)s")
bitacora = logging.getLogger("osu")


# 1.- CONEXION
#La app se conecta con app_osu (solo lee y escribe en las colecciones del juego)
def conectar():
    cliente = MongoClient(os.getenv("MONGO_HOST", "localhost"), int(os.getenv("MONGO_PORT", "27017")),
                          username=os.getenv("MONGO_APP_USER", "app_osu"), password=os.getenv("MONGO_APP_PASS"),
                          authSource=NOMBRE_BD, replicaset=os.getenv("MONGO_REPLICA_SET", "rs0"),
                          serverSelectionTimeoutMS=3000)
    bd = cliente[NOMBRE_BD]
    bd.command("ping") #si el servidor no responde o la contrasena esta mal, truena aqui
    audios = GridFSBucket(bd, bucket_name="audios")
    return cliente, bd, audios


# 2.- CUENTAS
#Hash de la contrasena con sal
def sacar_hash(clave, sal):
    return hashlib.pbkdf2_hmac("sha256", clave.encode(), bytes.fromhex(sal), 200000).hex()


def crear_cuenta(bd, usuario, clave, rol="jugador", pais=None, fecha=None):
    if not re.match(r"^[A-Za-z0-9_]{3,20}$", usuario):
        raise ValueError("El usuario debe tener de 3 a 20 letras, números o _")
    if len(clave) < 8:
        raise ValueError("La contraseña debe tener al menos 8 caracteres")

    sal = os.urandom(16).hex()
    cuenta = {
        "usuario": usuario,
        "clave_hash": sacar_hash(clave, sal),
        "clave_sal": sal,
        "rol": rol,
        "fecha_registro": fecha or datetime.now().replace(microsecond=0),
        "estadisticas": {"partidas": 0, "victorias": 0, "derrotas": 0, "puntaje_total": 0, "mejor_puntaje": 0,
                         "mejor_tiempo_seg": None, "precision_promedio": 0.0, "tiempo_jugado_seg": 0.0,
                         "calificaciones": {"S": 0, "A": 0, "B": 0, "C": 0, "D": 0}},
    }
    if pais:
        cuenta["pais"] = pais.upper()
    try:
        cuenta_id = bd.usuarios.insert_one(cuenta).inserted_id
    except DuplicateKeyError:
        raise ValueError("Ese nombre de usuario ya está ocupado")
    except WriteError:
        raise ValueError("MongoDB rechazó la cuenta, revisa los datos")
    bitacora.info("Cuenta creada: %s (%s)", usuario, rol)
    return cuenta_id


#Regresa la cuenta si la contrasena es correcta, si no None
def iniciar_sesion(bd, usuario, clave):
    cuenta = bd.usuarios.find_one({"usuario": usuario})
    if cuenta is None or not hmac.compare_digest(sacar_hash(clave, cuenta["clave_sal"]), cuenta["clave_hash"]):
        bitacora.warning("Inicio de sesion fallido: %s", usuario)
        return None
    bd.usuarios.update_one({"_id": cuenta["_id"]}, {"$set": {"ultimo_acceso": datetime.now().replace(microsecond=0)}})
    bitacora.info("Inicio de sesion: %s", usuario)
    return cuenta


#Borra la cuenta y sus partidas juntas (transaccion)
def borrar_cuenta(cliente, bd, usuario):
    cuenta = bd.usuarios.find_one({"usuario": usuario})
    if bd.mapas.count_documents({"creador_id": cuenta["_id"]}) > 0:
        raise ValueError("Esa cuenta tiene mapas, primero bórralos")
    with cliente.start_session() as sesion:
        with sesion.start_transaction():
            borradas = bd.partidas.delete_many({"usuario_id": cuenta["_id"]}, session=sesion).deleted_count
            bd.usuarios.delete_one({"_id": cuenta["_id"]}, session=sesion)
    bitacora.info("Cuenta borrada: %s con %s partidas", usuario, borradas)
    return borradas


# 3.- PARTIDAS
def calcular_puntaje(perfectos, buenos):
    return perfectos * PUNTOS_PERFECTO + buenos * PUNTOS_BIEN


#Puntos obtenidos entre los puntos si todas fueran perfectas
def calcular_precision(perfectos, buenos, fallos):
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


#Revisa el JSON del juego. El puntaje se vuelve a calcular para que no se pueda editar el archivo
def leer_partida(datos, niveles_validos):
    for campo in ["jugador", "fecha", "modo", "resultado", "duracion_seg", "niveles"]:
        if campo not in datos:
            raise ValueError(f"Al archivo le falta el campo {campo}")
    if datos["resultado"] not in ["victoria", "derrota"] or not datos["niveles"]:
        raise ValueError("El archivo no es una partida válida")

    niveles = []
    perfectos = buenos = fallos = 0
    for n in datos["niveles"]:
        if n["nivel_id"] not in niveles_validos:
            raise ValueError(f"El nivel {n['nivel_id']} no existe")
        p, b, f = int(n["perfectos"]), int(n["buenos"]), int(n["fallos"])
        precision = calcular_precision(p, b, f)
        niveles.append({"nivel_id": n["nivel_id"], "perfectos": p, "buenos": b, "fallos": f,
                        "puntaje": calcular_puntaje(p, b), "precision": precision,
                        "calificacion": calcular_calificacion(precision),
                        "tiempo_seg": float(n["tiempo_seg"]), "completado": bool(n["completado"])})
        perfectos += p
        buenos += b
        fallos += f

    precision = calcular_precision(perfectos, buenos, fallos)
    partida = {"fecha": datetime.fromisoformat(datos["fecha"]), "modo": "historia", "resultado": datos["resultado"],
               "duracion_seg": float(datos["duracion_seg"]), "puntaje_total": calcular_puntaje(perfectos, buenos),
               "precision": precision, "calificacion": calcular_calificacion(precision), "niveles": niveles}
    return datos["jugador"], partida


#El JSON del modo libre del juego: el mapa tiene que existir y estar aprobado
#Tampoco se aceptan mas notas de las que tiene el mapa (para que no se pueda editar el archivo)
def leer_partida_libre(datos, bd):
    for campo in ["jugador", "fecha", "modo", "mapa_id", "resultado", "duracion_seg", "perfectos", "buenos", "fallos"]:
        if campo not in datos:
            raise ValueError(f"Al archivo le falta el campo {campo}")
    try:
        mapa = bd.mapas.find_one({"_id": ObjectId(datos["mapa_id"]), "estado": "aprobado"}, {"num_notas": 1})
    except InvalidId:
        mapa = None
    if mapa is None:
        raise ValueError("Ese mapa no existe o no esta aprobado")
    p, b, f = int(datos["perfectos"]), int(datos["buenos"]), int(datos["fallos"])
    if min(p, b, f) < 0 or p + b + f > mapa["num_notas"]:
        raise ValueError("El numero de notas no cuadra con el mapa")
    partida = partida_libre(mapa["_id"], p, b, f, datos["duracion_seg"], datos["resultado"] == "victoria",
                            datetime.fromisoformat(datos["fecha"]))
    return datos["jugador"], partida


#Partida en un mapa de la comunidad (modo libre)
def partida_libre(mapa_id, perfectos, buenos, fallos, duracion_seg, gano, fecha):
    precision = calcular_precision(perfectos, buenos, fallos)
    return {"fecha": fecha, "modo": "libre", "mapa_id": mapa_id, "resultado": "victoria" if gano else "derrota",
            "duracion_seg": float(duracion_seg), "perfectos": perfectos, "buenos": buenos, "fallos": fallos,
            "puntaje_total": calcular_puntaje(perfectos, buenos), "precision": precision,
            "calificacion": calcular_calificacion(precision)}


#Guarda la partida y actualiza las estadisticas del jugador en una transaccion (o todo o nada)
def registrar_partida(cliente, bd, usuario_id, partida):
    partida["usuario_id"] = usuario_id
    gano = partida["resultado"] == "victoria"

    with cliente.start_session() as sesion:
        with sesion.start_transaction():
            e = bd.usuarios.find_one({"_id": usuario_id}, session=sesion)["estadisticas"]
            bd.partidas.insert_one(partida, session=sesion)

            #Promedio nuevo sin volver a leer todas sus partidas
            promedio = round((e["precision_promedio"] * e["partidas"] + partida["precision"]) / (e["partidas"] + 1), 2)
            cambios = {
                "$inc": {"estadisticas.partidas": 1,
                         "estadisticas.victorias" if gano else "estadisticas.derrotas": 1,
                         "estadisticas.puntaje_total": partida["puntaje_total"],
                         "estadisticas.tiempo_jugado_seg": partida["duracion_seg"],
                         "estadisticas.calificaciones." + partida["calificacion"]: 1},
                "$max": {"estadisticas.mejor_puntaje": partida["puntaje_total"]},
                "$set": {"estadisticas.precision_promedio": promedio},
            }
            #Mejor tiempo: solo victorias de historia
            if gano and partida["modo"] == "historia":
                if e["mejor_tiempo_seg"] is None or partida["duracion_seg"] < e["mejor_tiempo_seg"]:
                    cambios["$set"]["estadisticas.mejor_tiempo_seg"] = partida["duracion_seg"]
            bd.usuarios.update_one({"_id": usuario_id}, cambios, session=sesion)

            if partida["modo"] == "libre":
                bd.mapas.update_one({"_id": partida["mapa_id"]}, {"$inc": {"jugadas": 1}}, session=sesion)


# 4.- MAPAS
#Partitura del juego: bpm=, desfase= y un renglon "beat x y" por nota
def leer_partitura(texto):
    bpm, desfase, notas = None, 0.0, []
    for renglon in texto.splitlines():
        renglon = renglon.strip()
        if renglon.startswith("bpm="):
            bpm = float(renglon[4:])
        elif renglon.startswith("desfase="):
            desfase = float(renglon[8:])
        elif renglon and "=" not in renglon:
            t, x, y = renglon.split()
            notas.append({"t": float(t), "x": min(max(float(x), X_MIN), X_MAX), "y": min(max(float(y), Y_MIN), Y_MAX)})
    if bpm is None or not notas:
        raise ValueError("La partitura necesita bpm= y al menos una nota")
    return bpm, desfase, notas


#Si no suben partitura: una nota cada 2, 1 o medio beat en un lugar al azar
def generar_notas(bpm, desfase, duracion_seg, dificultad):
    separacion = {"facil": 2.0, "normal": 1.0, "dificil": 0.5}[dificultad]
    ultimo_beat = (duracion_seg - desfase - 1.5) * bpm / 60
    notas = []
    beat = 4.0
    while beat <= ultimo_beat:
        notas.append({"t": beat, "x": random.randint(X_MIN, X_MAX), "y": random.randint(Y_MIN, Y_MAX)})
        beat += separacion
    return notas


#GridFS no entra en transacciones: si el mapa no se guarda, se borra el audio que ya se subio (compensacion)
def subir_mapa(bd, audios, creador, datos, audio_bytes, notas):
    mapa = {
        "titulo": datos["titulo"].strip(),
        "artista": datos["artista"].strip(),
        "creador_id": creador["_id"],
        "estado": "pendiente",
        "bpm": float(datos["bpm"]),
        "desfase": float(datos["desfase"]),
        "duracion_seg": float(datos["duracion_seg"]),
        "dificultad": datos["dificultad"],
        "licencia": datos["licencia"],
        "notas": notas,
        "num_notas": len(notas),
        "fecha_subida": datetime.now().replace(microsecond=0),
        "descargas": 0,
        "jugadas": 0,
        "etiquetas": [e.strip().lower() for e in datos["etiquetas"] if e.strip()],
    }
    mapa["audio_id"] = audios.upload_from_stream(f"{mapa['artista']} - {mapa['titulo']}.ogg", io.BytesIO(audio_bytes))
    try:
        mapa_id = bd.mapas.insert_one(mapa).inserted_id
    except DuplicateKeyError:
        audios.delete(mapa["audio_id"])
        raise ValueError("Ya existe un mapa con ese título, artista y dificultad")
    except WriteError:
        audios.delete(mapa["audio_id"])
        raise ValueError("MongoDB rechazó el mapa, revisa los datos (la canción debe durar de 5 s a 10 min)")
    bitacora.info("Mapa subido por %s: %s", creador["usuario"], mapa["titulo"])
    return mapa_id


def revisar_mapa(bd, mapa_id, superadmin, aprobado, motivo=""):
    cambios = {"estado": "aprobado" if aprobado else "rechazado", "revisado_por": superadmin["_id"],
               "fecha_revision": datetime.now().replace(microsecond=0)}
    if not aprobado:
        cambios["motivo_rechazo"] = motivo or "Sin motivo"
    bd.mapas.update_one({"_id": mapa_id}, {"$set": cambios})
    bitacora.info("Mapa %s %s por %s", mapa_id, cambios["estado"], superadmin["usuario"])


#El mapa y sus partidas en transaccion, el audio despues
def borrar_mapa(cliente, bd, audios, mapa_id):
    mapa = bd.mapas.find_one({"_id": mapa_id})
    with cliente.start_session() as sesion:
        with sesion.start_transaction():
            borradas = bd.partidas.delete_many({"mapa_id": mapa_id}, session=sesion).deleted_count
            bd.mapas.delete_one({"_id": mapa_id}, session=sesion)
    audios.delete(mapa["audio_id"])
    bitacora.info("Mapa borrado: %s con %s partidas", mapa["titulo"], borradas)
    return borradas


#Nombre de la carpeta del mapa dentro del zip (sin los caracteres que Windows no deja en carpetas)
def carpeta_del_mapa(mapa):
    nombre = f"{mapa['artista']} - {mapa['titulo']} ({mapa['dificultad']})"
    return re.sub(r'[\\/:*?"<>|]', "", nombre)


#Zip con una carpeta (cancion.ogg y mapa.txt) para descomprimir en la carpeta canciones del juego
#mapa_id es para que el juego pueda subir la partida a ese mapa
def zip_del_mapa(bd, audios, mapa):
    audio = audios.open_download_stream(mapa["audio_id"]).read()
    renglones = [f"mapa_id={mapa['_id']}", f"titulo={mapa['titulo']}", f"artista={mapa['artista']}",
                 f"dificultad={mapa['dificultad']}", f"bpm={mapa['bpm']:g}", f"desfase={mapa['desfase']:g}", "musica=cancion.ogg"]
    for n in mapa["notas"]:
        renglones.append(f"{n['t']:g} {n['x']:g} {n['y']:g}")

    memoria = io.BytesIO()
    with zipfile.ZipFile(memoria, "w") as z:
        carpeta = carpeta_del_mapa(mapa)
        z.writestr(f"{carpeta}/cancion.ogg", audio)
        z.writestr(f"{carpeta}/mapa.txt", "\r\n".join(renglones) + "\r\n")
    bd.mapas.update_one({"_id": mapa["_id"]}, {"$inc": {"descargas": 1}})
    return memoria.getvalue()


# 5.- EXPLAIN
#Que indice usa una consulta. Sin indice MongoDB recorre toda la coleccion (COLLSCAN)
def indice_usado(bd, coleccion, pipeline):
    plan = bd.command("explain", {"aggregate": coleccion, "pipeline": pipeline, "cursor": {}}, verbosity="queryPlanner")
    nombres = sorted(set(re.findall(r"'indexName': '([^']+)'", str(plan))))
    if nombres:
        return ", ".join(nombres)
    return "ninguno (COLLSCAN)"
