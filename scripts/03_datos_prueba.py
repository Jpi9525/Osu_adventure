#Paso 3: llena la base con jugadores y partidas de prueba (para que los rankings y estadisticas tengan datos)
#Uso (desde la carpeta del proyecto):
#    python scripts/03_datos_prueba.py              -> 50 jugadores, unas 300 partidas
#    python scripts/03_datos_prueba.py --borrar     -> primero borra TODAS las partidas y jugadores
#
#Se conecta con el usuario admin del .env y guarda cada partida con la MISMA funcion (y transaccion)
#que usa la pagina "Subir partida". Los datos son inventados pero siguen las reglas del juego:
#los niveles van en orden, si pierdes un nivel la partida termina ahi, y cada nivel tiene sus notas

import os
import random
import sys
from datetime import datetime, timedelta

from dotenv import load_dotenv
from pymongo import MongoClient

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "src"))
from registro import ErrorPartida, preparar_partida, registrar_partida   #noqa: E402

load_dotenv()
NUM_JUGADORES = 50
random.seed(2026)   #misma semilla = mismos datos cada vez (asi los resultados se pueden repetir)

#Los niveles en el orden del juego: (id, notas de su partitura, segundos tipicos en el nivel)
NIVELES = [("tutorial", 32, 60), ("nivel_1", 76, 75), ("nivel_2", 74, 85)]

NOMBRES = ["Arquero", "Bardo", "Caballero", "Dragon", "Escudero", "Fenix", "Golem", "Hechicero", "Lancero",
           "Mago", "Ninja", "Paladin", "Ronin", "Sabio", "Templario", "Vikingo", "Zorro", "Druida", "Monje", "Rey"]


def jugar_nivel(habilidad, notas, segundos):
    """Simula un nivel. La habilidad (0 a 1) decide cuantas notas salen perfectas, bien o falladas"""
    perfectos = buenos = fallos = 0
    vida = 10   #medios corazones, como en el juego
    for _ in range(notas):
        r = random.random()
        falla = (1 - habilidad) * 0.35   #probabilidad de fallar una nota
        if r < falla:
            fallos += 1
            vida -= 2
        elif r < falla + (1 - habilidad) * 1.5:
            buenos += 1
            vida -= random.choice([0, 0, 0, 1])   #con un bien a veces el enemigo tambien pega
        else:
            perfectos += 1
        if vida <= 0:
            break
    gano = vida > 0
    tiempo = segundos * random.uniform(0.8, 1.4) * ((perfectos + buenos + fallos) / notas if not gano else 1)
    return {"perfectos": perfectos, "buenos": buenos, "fallos": fallos, "tiempo_seg": round(tiempo, 2), "completado": gano}


def partida_inventada(usuario, habilidad, fecha):
    """Juega los niveles en orden hasta perder o terminar. Regresa el mismo JSON que exporta el juego"""
    niveles = []
    for nivel_id, notas, segundos in NIVELES:
        resultado = jugar_nivel(habilidad, notas, segundos)
        resultado["nivel_id"] = nivel_id
        niveles.append(resultado)
        if not resultado["completado"]:
            break
    return {
        "jugador": usuario, "fecha": fecha.isoformat(timespec="seconds"), "modo": "historia",
        "resultado": "victoria" if niveles[-1]["completado"] and len(niveles) == len(NIVELES) else "derrota",
        "duracion_seg": round(sum(n["tiempo_seg"] for n in niveles), 2), "niveles": niveles,
    }


def main():
    cliente = MongoClient(os.getenv("MONGO_HOST", "localhost"), int(os.getenv("MONGO_PORT", "27017")),
                          username=os.getenv("MONGO_ADMIN_USER", "admin_osu"), password=os.getenv("MONGO_ADMIN_PASS"),
                          authSource=os.getenv("MONGO_DB", "osu_adventure"), replicaset=os.getenv("MONGO_REPLICA_SET", "rs0"),
                          serverSelectionTimeoutMS=3000)
    bd = cliente[os.getenv("MONGO_DB", "osu_adventure")]
    niveles_validos = {n["_id"] for n in bd.niveles.find({}, {"_id": 1})}

    if "--borrar" in sys.argv:
        print(f"Borrando {bd.partidas.count_documents({})} partidas y {bd.jugadores.count_documents({})} jugadores...")
        bd.partidas.delete_many({})
        bd.jugadores.delete_many({})

    hoy = datetime.now().replace(microsecond=0)
    guardadas = errores = 0
    for i in range(NUM_JUGADORES):
        usuario = f"{random.choice(NOMBRES)}_{random.randint(1, 999)}"
        habilidad = random.uniform(0.75, 0.99)   #unos juegan mejor que otros
        for _ in range(random.randint(1, 12)):
            fecha = hoy - timedelta(days=random.uniform(0, 60))
            try:
                nombre, partida = preparar_partida(partida_inventada(usuario, habilidad, fecha), niveles_validos)
                registrar_partida(cliente, bd, nombre, partida)
                guardadas += 1
            except ErrorPartida as e:
                errores += 1
                print(f"  No se guardo una partida de {usuario}: {e}")
            habilidad = min(0.99, habilidad + 0.01)   #con la practica mejoran un poquito

    print(f"Listo: {guardadas} partidas guardadas ({errores} con error)")
    print(f"Ahora hay {bd.jugadores.count_documents({})} jugadores y {bd.partidas.count_documents({})} partidas")


if __name__ == "__main__":
    main()
