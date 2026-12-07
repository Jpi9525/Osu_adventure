#Llena la base con cuentas, mapas y partidas de prueba
#python scripts/03_datos_prueba.py            -> agrega los datos
#python scripts/03_datos_prueba.py --borrar   -> primero borra cuentas, mapas y partidas

import os
import random
import sys
from datetime import datetime, timedelta

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "src"))
import bd as osu

random.seed(2026) #misma semilla, mismos datos
CLAVE_PRUEBA = os.getenv("PASS_CUENTAS_PRUEBA", "osu12345")
HOY = datetime.now().replace(microsecond=0)
CARPETA_CANCIONES = os.path.join(os.path.dirname(__file__), "..", "data", "canciones")

#(id del nivel, notas, segundos que se tarda)
NIVELES = [("tutorial", 32, 60), ("nivel_1", 76, 75), ("nivel_2", 74, 85)]
#(archivo, titulo, artista, bpm, duracion en segundos)
CANCIONES = [("tutorial.ogg", "Himno a la alegria", "Beethoven", 96, 52.0),
             ("nivel1.ogg", "En la gruta del rey de la montana", "Grieg", 138, 54.17),
             ("nivel2.ogg", "Tocata y fuga en re menor", "Bach", 112, 64.14)]
NOMBRES = ["Arquero", "Bardo", "Caballero", "Dragon", "Escudero", "Fenix", "Golem", "Hechicero", "Lancero",
           "Mago", "Ninja", "Paladin", "Ronin", "Sabio", "Templario", "Vikingo", "Zorro", "Druida", "Monje", "Rey"]
PAISES = ["MX", "MX", "MX", "US", "AR", "CO", "ES", "CL", "PE", "JP"]


def tocar(habilidad, notas):
    perfectos = buenos = fallos = 0
    vida = 10 #medios corazones
    for _ in range(notas):
        r = random.random()
        falla = (1 - habilidad) * 0.35
        if r < falla:
            fallos += 1
            vida -= 2
        elif r < falla + (1 - habilidad) * 1.5:
            buenos += 1
            vida -= random.choice([0, 0, 0, 1])
        else:
            perfectos += 1
        if vida <= 0:
            break
    return perfectos, buenos, fallos, vida > 0


def partida_historia(usuario, habilidad, fecha):
    niveles = []
    for nivel_id, notas, segundos in NIVELES:
        p, b, f, gano = tocar(habilidad, notas)
        avance = 1 if gano else (p + b + f) / notas
        niveles.append({"nivel_id": nivel_id, "perfectos": p, "buenos": b, "fallos": f,
                        "tiempo_seg": round(segundos * random.uniform(0.8, 1.4) * avance, 2), "completado": gano})
        if not gano:
            break
    return {"jugador": usuario, "fecha": fecha.isoformat(timespec="seconds"), "modo": "historia",
            "resultado": "victoria" if len(niveles) == len(NIVELES) and niveles[-1]["completado"] else "derrota",
            "duracion_seg": round(sum(n["tiempo_seg"] for n in niveles), 2), "niveles": niveles}


def main():
    cliente, bd, audios = osu.conectar()

    if "--borrar" in sys.argv:
        print(f"Borrando {bd.usuarios.count_documents({})} cuentas, {bd.mapas.count_documents({})} mapas "
              f"y {bd.partidas.count_documents({})} partidas...")
        for m in bd.mapas.find({}, {"audio_id": 1}):
            audios.delete(m["audio_id"])
        bd.partidas.delete_many({})
        bd.mapas.delete_many({})
        bd.usuarios.delete_many({})

    # 1.- CUENTAS
    superadmin = os.getenv("SUPERADMIN_USER", "Jpi9525")
    if bd.usuarios.find_one({"usuario": superadmin}) is None:
        osu.crear_cuenta(bd, superadmin, os.getenv("SUPERADMIN_PASS"), rol="superadmin", pais="MX",
                     fecha=HOY - timedelta(days=90))
    admin = bd.usuarios.find_one({"usuario": superadmin})

    jugadores = [] #(cuenta, habilidad)
    creadores = []
    while len(jugadores) < 49:
        nombre = f"{random.choice(NOMBRES)}_{random.randint(1, 999)}"
        if bd.usuarios.find_one({"usuario": nombre}):
            continue
        rol = "creador" if len(creadores) < 3 else "jugador"
        cuenta_id = osu.crear_cuenta(bd, nombre, CLAVE_PRUEBA, rol=rol, pais=random.choice(PAISES),
                                 fecha=HOY - timedelta(days=random.uniform(60, 90)))
        cuenta = bd.usuarios.find_one({"_id": cuenta_id})
        jugadores.append((cuenta, random.uniform(0.75, 0.99)))
        if rol == "creador":
            creadores.append(cuenta)
    print(f"Cuentas: 1 superadmin ({superadmin}), {len(creadores)} creadores y {len(jugadores) - len(creadores)} jugadores")

    # 2.- MAPAS
    #Cada cancion en 3 dificultades: facil y normal aprobados, dificil pendiente (uno rechazado)
    mapas = []
    for i, (archivo, titulo, artista, bpm, duracion) in enumerate(CANCIONES):
        with open(os.path.join(CARPETA_CANCIONES, archivo), "rb") as f:
            audio = f.read()
        for j, dificultad in enumerate(["facil", "normal", "dificil"]):
            creador = creadores[(i + j) % len(creadores)]
            notas = osu.generar_notas(bpm, 0, duracion, dificultad)
            datos = {"titulo": titulo, "artista": artista, "dificultad": dificultad, "licencia": "dominio_publico",
                     "bpm": bpm, "desfase": 0, "duracion_seg": duracion, "etiquetas": ["clasica", dificultad]}
            mapa_id = osu.subir_mapa(bd, audios, creador, datos, audio, notas)
            if j < 2:
                osu.revisar_mapa(bd, mapa_id, admin, True)
                mapas.append(bd.mapas.find_one({"_id": mapa_id}))
            elif i == 0:
                osu.revisar_mapa(bd, mapa_id, admin, False, "Demasiadas notas juntas al final")
    print(f"Mapas: {bd.mapas.count_documents({'estado': 'aprobado'})} aprobados, "
          f"{bd.mapas.count_documents({'estado': 'pendiente'})} pendientes, {bd.mapas.count_documents({'estado': 'rechazado'})} rechazado")

    # 3.- PARTIDAS
    #Se guardan con la misma transaccion que usa la pagina
    niveles_validos = {n["_id"] for n in bd.niveles.find({}, {"_id": 1})}
    guardadas = 0
    for cuenta, habilidad in jugadores:
        for _ in range(random.randint(1, 12)):
            fecha = HOY - timedelta(days=random.uniform(0, 60))
            if random.random() < 0.6:
                _, partida = osu.leer_partida(partida_historia(cuenta["usuario"], habilidad, fecha), niveles_validos)
            else:
                mapa = random.choice(mapas)
                p, b, f, gano = tocar(habilidad, mapa["num_notas"])
                avance = 1 if gano else (p + b + f) / mapa["num_notas"]
                partida = osu.partida_libre(mapa["_id"], p, b, f, mapa["duracion_seg"] * avance, gano, fecha)
            osu.registrar_partida(cliente, bd, cuenta["_id"], partida)
            guardadas += 1
            habilidad = min(0.99, habilidad + 0.01) #mejora con la practica
    for m in mapas: #descargas al azar
        bd.mapas.update_one({"_id": m["_id"]}, {"$inc": {"descargas": random.randint(5, 80)}})

    print(f"Partidas: {guardadas} guardadas ({bd.partidas.count_documents({'modo': 'historia'})} de historia, "
          f"{bd.partidas.count_documents({'modo': 'libre'})} de mapas)")
    print(f"Listo. Entra con {superadmin} (superadmin) o con cualquier jugador y la contrasena {CLAVE_PRUEBA}")


if __name__ == "__main__":
    main()
