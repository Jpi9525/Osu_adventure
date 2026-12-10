#Osu Adventure - pagina de la base de datos
#Para correrla: python -m streamlit run src/app.py

import json
import re
import time

import pandas as pd
import plotly.express as px
import streamlit as st
from pymongo.errors import DuplicateKeyError, PyMongoError, WriteError

import bd as osu

st.set_page_config(page_title="Osu Adventure", page_icon="🎵", layout="wide")

#En la base se guarda el codigo de 2 letras, aqui solo se elige por nombre
PAISES = {"Argentina": "AR", "Bolivia": "BO", "Brasil": "BR", "Canadá": "CA", "Chile": "CL", "Colombia": "CO",
          "Costa Rica": "CR", "Cuba": "CU", "Ecuador": "EC", "El Salvador": "SV", "España": "ES",
          "Estados Unidos": "US", "Guatemala": "GT", "Honduras": "HN", "Japón": "JP", "México": "MX",
          "Nicaragua": "NI", "Panamá": "PA", "Paraguay": "PY", "Perú": "PE", "Puerto Rico": "PR",
          "República Dominicana": "DO", "Uruguay": "UY", "Venezuela": "VE"}


# 1.- CONEXION
#Se abre una sola vez para todos
@st.cache_resource
def conexion():
    return osu.conectar()

try:
    cliente, bd, audios = conexion()
except PyMongoError:
    st.error("No se pudo conectar a MongoDB. Revisa que el servicio esté prendido y el usuario del .env")
    st.stop()


# 2.- INICIO DE SESION
#cuenta = None es invitado
if "cuenta" not in st.session_state:
    st.title("Osu Adventure")
    st.caption("La máscara de la mala suerte")
    st.session_state.setdefault("intentos", 0)
    st.session_state.setdefault("bloqueado_hasta", 0)

    tab_entrar, tab_crear = st.tabs(["Iniciar sesión", "Crear cuenta"])

    with tab_entrar:
        #Despues de 5 intentos mal se bloquea 30 segundos
        faltan = st.session_state["bloqueado_hasta"] - time.time()
        if faltan > 0:
            st.error(f"Demasiados intentos. Espera {int(faltan) + 1} segundos")
        else:
            with st.form("entrar"):
                usuario = st.text_input("Usuario")
                clave = st.text_input("Contraseña", type="password")
                entrar = st.form_submit_button("Entrar")
            if entrar:
                cuenta = osu.iniciar_sesion(bd, usuario.strip(), clave)
                if cuenta is None:
                    st.session_state["intentos"] += 1
                    if st.session_state["intentos"] >= 5:
                        st.session_state["bloqueado_hasta"] = time.time() + 30
                        st.session_state["intentos"] = 0
                    st.error("Usuario o contraseña incorrectos")
                else:
                    st.session_state["intentos"] = 0
                    st.session_state["cuenta"] = cuenta
                    st.rerun()

    #Toda cuenta nueva es jugador
    with tab_crear:
        with st.form("crear"):
            nuevo = st.text_input("Usuario (3 a 20 letras, números o _)")
            clave1 = st.text_input("Contraseña (mínimo 8)", type="password")
            clave2 = st.text_input("Repite la contraseña", type="password")
            pais = st.selectbox("País", list(PAISES), index=None, placeholder="Elige tu país (opcional)")
            crear = st.form_submit_button("Crear cuenta")
        if crear:
            if clave1 != clave2:
                st.error("Las contraseñas no coinciden")
            else:
                try:
                    osu.crear_cuenta(bd, nuevo.strip(), clave1, pais=PAISES.get(pais))
                    st.session_state["cuenta"] = osu.iniciar_sesion(bd, nuevo.strip(), clave1)
                    st.rerun()
                except ValueError as error:
                    st.error(str(error))

    st.divider()
    if st.button("Entrar como invitado"):
        st.session_state["cuenta"] = None
        st.rerun()
    st.stop()

cuenta = st.session_state["cuenta"]
rol = cuenta["rol"] if cuenta else "invitado"


# 3.- MENU SEGUN EL ROL
MENU = {
    "invitado": ["Inicio", "Perfil", "Rankings", "Mapas"],
    "jugador": ["Inicio", "Perfil", "Rankings", "Mapas", "Mis partidas"],
    "creador": ["Inicio", "Perfil", "Rankings", "Mapas", "Mis partidas", "Subir mapa"],
    "superadmin": ["Inicio", "Perfil", "Rankings", "Mapas", "Mis partidas", "Subir mapa", "Revisar mapas", "Administración"],
}

with st.sidebar:
    st.header("Osu Adventure")
    if cuenta:
        st.write(f"**{cuenta['usuario']}** · {rol}")
    else:
        st.write("**Invitado** (tus partidas solo se guardan en tu compu)")
    pagina = st.radio("Menú", MENU[rol])
    if st.button("Cerrar sesión" if cuenta else "Iniciar sesión"):
        del st.session_state["cuenta"]
        st.rerun()

#Aviso que sobrevive al st.rerun()
if "aviso" in st.session_state:
    st.success(st.session_state.pop("aviso"))


#Para la pagina de rankings: cada consulta se puede ver con el indice que uso (explain)
def ver_consulta(coleccion, pipeline):
    with st.expander("Ver la consulta"):
        st.code(f"db.{coleccion}.aggregate({json.dumps(pipeline, indent=2, default=str, ensure_ascii=False)})", language="javascript")
        st.write(f"Índice usado: **{osu.indice_usado(bd, coleccion, pipeline)}**")


#Despues del $group se busca el nombre del jugador con $lookup
def con_nombre(pipeline):
    return pipeline + [
        {"$lookup": {"from": "usuarios", "localField": "_id", "foreignField": "_id", "as": "jugador"}},
        {"$unwind": "$jugador"},
    ]


# 4.- INICIO
if pagina == "Inicio":
    st.title("Osu Adventure")
    colum1, colum2, colum3, colum4 = st.columns(4)
    colum1.metric("Jugadores", bd.usuarios.count_documents({}))
    colum2.metric("Partidas jugadas", bd.partidas.count_documents({}))
    colum3.metric("Mapas aprobados", bd.mapas.count_documents({"estado": "aprobado"}))
    colum4.metric("Mapas pendientes", bd.mapas.count_documents({"estado": "pendiente"}))

    #Top 10 por puntaje total (indice ranking_usuarios)
    st.subheader("Top 10 jugadores")
    top = bd.usuarios.find().sort("estadisticas.puntaje_total", -1).limit(10)
    filas = []
    for i, u in enumerate(top):
        filas.append({"#": i + 1, "Jugador": u["usuario"], "País": u.get("pais", ""),
                      "Puntaje total": u["estadisticas"]["puntaje_total"],
                      "Precisión": u["estadisticas"]["precision_promedio"],
                      "Partidas": u["estadisticas"]["partidas"]})
    st.dataframe(pd.DataFrame(filas), hide_index=True)


# 5.- PERFIL
#Cualquiera puede ver cualquier perfil, por defecto el propio
elif pagina == "Perfil":
    nombres = [u["usuario"] for u in bd.usuarios.find({}, {"usuario": 1}).sort("usuario", 1)]
    inicial = nombres.index(cuenta["usuario"]) if cuenta else 0
    jugador = bd.usuarios.find_one({"usuario": st.selectbox("Ver el perfil de", nombres, index=inicial)})
    e = jugador["estadisticas"]

    st.title(jugador["usuario"])
    st.caption(f"{jugador['rol']} · {jugador.get('pais', '--')} · se unió el {jugador['fecha_registro']:%d/%m/%Y}")

    #Ranking = cuantos tienen mas puntaje + 1
    posicion = bd.usuarios.count_documents({"estadisticas.puntaje_total": {"$gt": e["puntaje_total"]}}) + 1
    colum1, colum2, colum3, colum4 = st.columns(4)
    colum1.metric("Ranking global", f"#{posicion}")
    colum2.metric("Puntaje total", f"{e['puntaje_total']:,}")
    colum3.metric("Precisión", f"{e['precision_promedio']:.2f} %")
    colum4.metric("Partidas", e["partidas"])
    colum1, colum2, colum3, colum4 = st.columns(4)
    colum1.metric("Victorias", e["victorias"])
    colum2.metric("Mejor puntaje", f"{e['mejor_puntaje']:,}")
    colum3.metric("Mejor tiempo (historia)", f"{e['mejor_tiempo_seg']:.0f} s" if e["mejor_tiempo_seg"] else "--")
    colum4.metric("Tiempo jugado", f"{e['tiempo_jugado_seg'] / 3600:.1f} h")

    st.subheader("Calificaciones")
    columnas = st.columns(5)
    for i, letra in enumerate("SABCD"):
        columnas[i].metric(letra, e["calificaciones"][letra])

    if e["partidas"] == 0:
        st.info("Este jugador todavía no tiene partidas")
        st.stop()

    #$lookup = join con mapas para sacar el titulo (solo las partidas libres tienen mapa_id)
    st.subheader("Mejores partidas")
    mejores = bd.partidas.aggregate([
        {"$match": {"usuario_id": jugador["_id"]}},
        {"$sort": {"puntaje_total": -1}},
        {"$limit": 5},
        {"$lookup": {"from": "mapas", "localField": "mapa_id", "foreignField": "_id", "as": "mapa"}},
    ])
    filas = []
    for p in mejores:
        filas.append({"Fecha": p["fecha"].date(), "Modo": p["modo"],
                      "Mapa": p["mapa"][0]["titulo"] if p["mapa"] else "Historia",
                      "Puntaje": p["puntaje_total"], "Precisión": p["precision"],
                      "Calificación": p["calificacion"], "Resultado": p["resultado"]})
    st.dataframe(pd.DataFrame(filas), hide_index=True)

    st.subheader("Precisión partida tras partida")
    partidas = bd.partidas.find({"usuario_id": jugador["_id"]}, {"fecha": 1, "precision": 1}).sort("fecha", 1)
    df = pd.DataFrame(list(partidas))
    st.plotly_chart(px.line(df, x="fecha", y="precision", markers=True))


# 6.- MAPAS
elif pagina == "Mapas":
    st.title("Mapas")
    colum1, colum2 = st.columns([3, 1])
    buscar = colum1.text_input("Buscar por título, artista o etiqueta")
    dificultad = colum2.selectbox("Dificultad", ["todas", "facil", "normal", "dificil"])

    #$text usa el indice de texto
    filtro = {"estado": "aprobado"}
    if buscar:
        filtro["$text"] = {"$search": buscar}
    if dificultad != "todas":
        filtro["dificultad"] = dificultad

    mapas = list(bd.mapas.aggregate([
        {"$match": filtro},
        {"$sort": {"descargas": -1}},
        {"$lookup": {"from": "usuarios", "localField": "creador_id", "foreignField": "_id", "as": "creador"}},
        {"$project": {"notas": 0}},
    ]))
    if not mapas:
        st.info("No hay mapas con esa búsqueda")
        st.stop()

    filas = []
    for m in mapas:
        filas.append({"Título": m["titulo"], "Artista": m["artista"], "Creador": m["creador"][0]["usuario"],
                      "Dificultad": m["dificultad"], "BPM": m["bpm"], "Notas": m["num_notas"],
                      "Duración (s)": round(m["duracion_seg"]), "Descargas": m["descargas"], "Jugadas": m["jugadas"]})
    st.dataframe(pd.DataFrame(filas), hide_index=True)

    nombres = [f"{m['artista']} - {m['titulo']} ({m['dificultad']})" for m in mapas]
    elegido = mapas[nombres.index(st.selectbox("Mapa", nombres))]
    st.audio(audios.open_download_stream(elegido["audio_id"]).read(), format="audio/ogg")
    if st.button("Preparar descarga"):
        datos = osu.zip_del_mapa(bd, audios, bd.mapas.find_one({"_id": elegido["_id"]}))
        st.download_button("Descargar .zip", datos, file_name=f"{osu.carpeta_del_mapa(elegido)}.zip", mime="application/zip")
        st.caption("Descomprímelo en la carpeta canciones del juego y búscalo en Modo libre")


# 7.- MIS PARTIDAS
elif pagina == "Mis partidas":
    st.title("Mis partidas")

    #Subir los JSON que guarda el juego en la carpeta partidas
    with st.expander("Subir partidas guardadas en la compu"):
        archivos = st.file_uploader("Archivos JSON", type="json", accept_multiple_files=True)
        if archivos and st.button("Guardar partidas"):
            niveles_validos = [n["_id"] for n in bd.niveles.find()]
            for archivo in archivos:
                try:
                    datos = json.load(archivo)
                    if datos.get("modo") == "libre":
                        jugador, partida = osu.leer_partida_libre(datos, bd)
                    else:
                        jugador, partida = osu.leer_partida(datos, niveles_validos)
                    if jugador != cuenta["usuario"] and rol != "superadmin":
                        raise ValueError(f"esta partida es de {jugador}, no tuya")
                    dueno = bd.usuarios.find_one({"usuario": jugador})
                    if dueno is None:
                        raise ValueError(f"la cuenta {jugador} no existe")
                    osu.registrar_partida(cliente, bd, dueno["_id"], partida)
                    st.success(f"{archivo.name}: guardada ({partida['puntaje_total']} puntos, {partida['calificacion']})")
                except (ValueError, KeyError) as error:
                    st.error(f"{archivo.name}: {error}")
                except WriteError:
                    st.error(f"{archivo.name}: MongoDB la rechazó (no cumple el $jsonSchema)")

    partidas = list(bd.partidas.aggregate([
        {"$match": {"usuario_id": cuenta["_id"]}},
        {"$sort": {"fecha": -1}},
        {"$lookup": {"from": "mapas", "localField": "mapa_id", "foreignField": "_id", "as": "mapa"}},
    ]))
    if not partidas:
        st.info("Todavía no tienes partidas")
        st.stop()

    filas = []
    for p in partidas:
        filas.append({"Fecha": p["fecha"], "Modo": p["modo"], "Mapa": p["mapa"][0]["titulo"] if p["mapa"] else "Historia",
                      "Resultado": p["resultado"], "Puntaje": p["puntaje_total"], "Precisión": p["precision"],
                      "Calificación": p["calificacion"], "Duración (s)": round(p["duracion_seg"])})
    st.dataframe(pd.DataFrame(filas), hide_index=True)

    #Los niveles vienen dentro de la misma partida (embebidos)
    historia = [p for p in partidas if p["modo"] == "historia"]
    if historia:
        st.subheader("Detalle de una partida de historia")
        nombres = [f"{p['fecha']:%d/%m/%Y %H:%M} · {p['puntaje_total']} pts" for p in historia]
        elegida = historia[nombres.index(st.selectbox("Partida", nombres))]
        st.dataframe(pd.DataFrame(elegida["niveles"]), hide_index=True)


# 8.- SUBIR MAPA
elif pagina == "Subir mapa":
    st.title("Subir mapa")
    with st.form("subir_mapa", clear_on_submit=True):
        colum1, colum2 = st.columns(2)
        titulo = colum1.text_input("Título")
        artista = colum2.text_input("Artista")
        dificultad = colum1.selectbox("Dificultad", ["facil", "normal", "dificil"])
        licencia = colum2.selectbox("Licencia de la música", ["dominio_publico", "CC0", "CC-BY", "CC-BY-SA", "propia"])
        duracion = colum1.number_input("Duración de la canción (s)", min_value=5.0, max_value=600.0, value=60.0)
        etiquetas = colum2.text_input("Etiquetas separadas por coma")
        audio = st.file_uploader("Canción (.ogg)", type="ogg")
        partitura = st.file_uploader("Partitura (.txt, opcional)", type="txt")
        colum1, colum2 = st.columns(2)
        bpm = colum1.number_input("BPM (si no subes partitura)", min_value=30.0, max_value=300.0, value=120.0)
        desfase = colum2.number_input("Desfase en segundos (si no subes partitura)", min_value=0.0, value=0.0)
        subir = st.form_submit_button("Subir mapa")

    if subir:
        try:
            if not titulo.strip() or not artista.strip() or audio is None:
                raise ValueError("Faltan el título, el artista o la canción")
            if partitura is not None:
                bpm, desfase, notas = osu.leer_partitura(partitura.getvalue().decode())
            else:
                notas = osu.generar_notas(bpm, desfase, duracion, dificultad)
            datos = {"titulo": titulo, "artista": artista, "dificultad": dificultad, "licencia": licencia,
                     "bpm": bpm, "desfase": desfase, "duracion_seg": duracion, "etiquetas": etiquetas.split(",")}
            osu.subir_mapa(bd, audios, cuenta, datos, audio.getvalue(), notas)
            st.success(f"Mapa subido con {len(notas)} notas. Queda pendiente hasta que lo revise un superadmin")
        except ValueError as error:
            st.error(str(error))

    st.subheader("Mis mapas")
    mios = list(bd.mapas.find({"creador_id": cuenta["_id"]}, {"notas": 0}).sort("fecha_subida", -1))
    if not mios:
        st.info("Todavía no has subido mapas")
        st.stop()

    filas = []
    for m in mios:
        filas.append({"Título": m["titulo"], "Artista": m["artista"], "Dificultad": m["dificultad"],
                      "Estado": m["estado"], "Motivo": m.get("motivo_rechazo", ""),
                      "Descargas": m["descargas"], "Jugadas": m["jugadas"]})
    st.dataframe(pd.DataFrame(filas), hide_index=True)

    with st.form("borrar_mapa"):
        nombres = [f"{m['artista']} - {m['titulo']} ({m['dificultad']})" for m in mios]
        elegido = st.selectbox("Borrar mapa", nombres)
        seguro = st.checkbox("Sí, borrar el mapa, su canción y sus partidas")
        borrar = st.form_submit_button("Borrar")
    if borrar and seguro:
        borradas = osu.borrar_mapa(cliente, bd, audios, mios[nombres.index(elegido)]["_id"])
        st.session_state["aviso"] = f"Mapa borrado junto con {borradas} partidas"
        st.rerun()


# 9.- REVISAR MAPAS
elif pagina == "Revisar mapas":
    st.title("Revisar mapas")
    pendientes = list(bd.mapas.aggregate([
        {"$match": {"estado": "pendiente"}},
        {"$sort": {"fecha_subida": 1}},
        {"$lookup": {"from": "usuarios", "localField": "creador_id", "foreignField": "_id", "as": "creador"}},
    ]))
    if not pendientes:
        st.success("No hay mapas pendientes")
        st.stop()

    for m in pendientes:
        with st.container(border=True):
            st.write(f"**{m['artista']} - {m['titulo']}** · {m['dificultad']} · {m['num_notas']} notas · "
                     f"{m['bpm']:g} BPM · licencia {m['licencia']} · subido por {m['creador'][0]['usuario']}")
            st.audio(audios.open_download_stream(m["audio_id"]).read(), format="audio/ogg")
            colum1, colum2, colum3 = st.columns([1, 1, 3])
            motivo = colum3.text_input("Motivo (si se rechaza)", key=f"motivo_{m['_id']}")
            if colum1.button("Aprobar", key=f"aprobar_{m['_id']}"):
                osu.revisar_mapa(bd, m["_id"], cuenta, True)
                st.rerun()
            if colum2.button("Rechazar", key=f"rechazar_{m['_id']}"):
                osu.revisar_mapa(bd, m["_id"], cuenta, False, motivo)
                st.rerun()


# 10.- ADMINISTRACION
elif pagina == "Administración":
    st.title("Administración")
    tab_cuentas, tab_niveles = st.tabs(["Cuentas", "Niveles"])

    with tab_cuentas:
        #$regex con "i" para que no importen las mayusculas
        buscar = st.text_input("Buscar cuenta")
        filtro = {"usuario": {"$regex": re.escape(buscar), "$options": "i"}} if buscar else {}
        lista = list(bd.usuarios.find(filtro, {"clave_hash": 0, "clave_sal": 0}).sort("usuario", 1))
        filas = []
        for u in lista:
            filas.append({"Usuario": u["usuario"], "Rol": u["rol"], "País": u.get("pais", ""),
                          "Registro": u["fecha_registro"].date(), "Partidas": u["estadisticas"]["partidas"],
                          "Puntaje total": u["estadisticas"]["puntaje_total"]})
        st.dataframe(pd.DataFrame(filas), hide_index=True)

        #No te puedes cambiar ni borrar a ti mismo
        otros = [u["usuario"] for u in lista if u["usuario"] != cuenta["usuario"]]
        colum1, colum2 = st.columns(2)
        with colum1.form("cambiar_rol"):
            quien = st.selectbox("Cuenta", otros, key="rol_cuenta")
            nuevo_rol = st.selectbox("Rol nuevo", osu.ROLES)
            if st.form_submit_button("Cambiar rol") and quien:
                bd.usuarios.update_one({"usuario": quien}, {"$set": {"rol": nuevo_rol}})
                osu.bitacora.info("Rol de %s cambiado a %s", quien, nuevo_rol)
                st.session_state["aviso"] = f"{quien} ahora es {nuevo_rol}"
                st.rerun()
        with colum2.form("borrar_cuenta"):
            quien = st.selectbox("Cuenta", otros, key="borrar_cuenta")
            seguro = st.checkbox("Sí, borrar también todas sus partidas")
            if st.form_submit_button("Borrar cuenta") and quien and seguro:
                try:
                    borradas = osu.borrar_cuenta(cliente, bd, quien)
                    st.session_state["aviso"] = f"Se borró a {quien} y sus {borradas} partidas"
                    st.rerun()
                except ValueError as error:
                    st.error(str(error))

    with tab_niveles:
        niveles = list(bd.niveles.find().sort("numero", 1))
        st.dataframe(pd.DataFrame(niveles), hide_index=True)

        with st.form("agregar_nivel"):
            st.write("**Agregar nivel**")
            colum1, colum2 = st.columns(2)
            id_nivel = colum1.text_input("Id (por ejemplo nivel_3)")
            nombre = colum2.text_input("Nombre")
            enemigo = colum1.text_input("Enemigo")
            cancion = colum2.text_input("Canción (.ogg)")
            bpm = colum1.number_input("BPM", min_value=30.0, max_value=300.0, value=120.0)
            num_notas = colum2.number_input("Número de notas", min_value=1, value=30)
            dificultad = st.selectbox("Dificultad", ["facil", "normal", "dificil"])
            if st.form_submit_button("Agregar"):
                try:
                    bd.niveles.insert_one({"_id": id_nivel.strip(), "numero": len(niveles), "nombre": nombre.strip(),
                                           "enemigo": enemigo.strip(), "bpm": bpm, "num_notas": int(num_notas),
                                           "cancion": cancion.strip(), "dificultad": dificultad})
                    st.session_state["aviso"] = f"Nivel {id_nivel} agregado"
                    st.rerun()
                except DuplicateKeyError:
                    st.error("Ya existe un nivel con ese id")
                except WriteError:
                    st.error("MongoDB rechazó el nivel, llena todos los campos")

        #Solo se borra si ninguna partida lo usa (Mongo no tiene llaves foraneas)
        quitar = st.selectbox("Borrar nivel", [n["_id"] for n in niveles])
        if st.button("Borrar nivel"):
            usadas = bd.partidas.count_documents({"niveles.nivel_id": quitar})
            if usadas > 0:
                st.error(f"No se puede borrar {quitar}: lo usan {usadas} partidas")
            else:
                bd.niveles.delete_one({"_id": quitar})
                st.session_state["aviso"] = f"Nivel {quitar} borrado"
                st.rerun()


# 11.- RANKINGS
elif pagina == "Rankings":
    st.title("Rankings")
    tab_nivel, tab_speedrun, tab_mapa, tab_stats = st.tabs(["Por nivel", "Speedrun", "Por mapa", "Estadísticas"])

    #Top 10 de un nivel: el mejor puntaje de cada jugador en ese nivel
    with tab_nivel:
        niveles = list(bd.niveles.find().sort("numero", 1))
        nombres = [n["nombre"] for n in niveles]
        nivel = niveles[nombres.index(st.selectbox("Nivel", nombres))]
        pipeline = [
            {"$match": {"niveles.nivel_id": nivel["_id"]}},
            {"$unwind": "$niveles"},
            {"$match": {"niveles.nivel_id": nivel["_id"]}},
            {"$sort": {"niveles.puntaje": -1}},
            {"$group": {"_id": "$usuario_id", "puntaje": {"$first": "$niveles.puntaje"},
                        "precision": {"$first": "$niveles.precision"}, "calificacion": {"$first": "$niveles.calificacion"}}},
            {"$sort": {"puntaje": -1}},
            {"$limit": 10},
        ]
        filas = []
        for i, r in enumerate(bd.partidas.aggregate(con_nombre(pipeline))):
            filas.append({"#": i + 1, "Jugador": r["jugador"]["usuario"], "Puntaje": r["puntaje"],
                          "Precisión": r["precision"], "Calificación": r["calificacion"]})
        if filas:
            st.dataframe(pd.DataFrame(filas), hide_index=True)
        else:
            st.info("Nadie ha jugado este nivel")
        ver_consulta("partidas", pipeline)

    #Los que terminaron la historia mas rapido (el mejor tiempo de cada uno)
    with tab_speedrun:
        pipeline = [
            {"$match": {"modo": "historia", "resultado": "victoria"}},
            {"$sort": {"duracion_seg": 1}},
            {"$group": {"_id": "$usuario_id", "tiempo": {"$first": "$duracion_seg"}, "fecha": {"$first": "$fecha"}}},
            {"$sort": {"tiempo": 1}},
            {"$limit": 10},
        ]
        filas = []
        for i, r in enumerate(bd.partidas.aggregate(con_nombre(pipeline))):
            filas.append({"#": i + 1, "Jugador": r["jugador"]["usuario"], "Tiempo": f"{int(r['tiempo'] // 60)}:{int(r['tiempo'] % 60):02d}",
                          "Fecha": r["fecha"].date()})
        if filas:
            st.dataframe(pd.DataFrame(filas), hide_index=True)
        else:
            st.info("Nadie ha terminado la historia")
        ver_consulta("partidas", pipeline)

    #Top 10 de un mapa de la comunidad
    with tab_mapa:
        mapas = list(bd.mapas.find({"estado": "aprobado"}, {"titulo": 1, "artista": 1, "dificultad": 1}).sort("titulo", 1))
        if not mapas:
            st.info("No hay mapas aprobados")
        else:
            nombres = [f"{m['artista']} - {m['titulo']} ({m['dificultad']})" for m in mapas]
            mapa = mapas[nombres.index(st.selectbox("Mapa", nombres))]
            pipeline = [
                {"$match": {"modo": "libre", "mapa_id": mapa["_id"]}},
                {"$sort": {"puntaje_total": -1}},
                {"$group": {"_id": "$usuario_id", "puntaje": {"$first": "$puntaje_total"},
                            "precision": {"$first": "$precision"}, "calificacion": {"$first": "$calificacion"}}},
                {"$sort": {"puntaje": -1}},
                {"$limit": 10},
            ]
            filas = []
            for i, r in enumerate(bd.partidas.aggregate(con_nombre(pipeline))):
                filas.append({"#": i + 1, "Jugador": r["jugador"]["usuario"], "Puntaje": r["puntaje"],
                              "Precisión": r["precision"], "Calificación": r["calificacion"]})
            if filas:
                st.dataframe(pd.DataFrame(filas), hide_index=True)
            else:
                st.info("Nadie ha jugado este mapa")
            ver_consulta("partidas", pipeline)

    with tab_stats:
        #Que tan dificil es cada nivel: intentos, % completado y precision promedio
        st.subheader("Dificultad de cada nivel")
        pipeline = [
            {"$unwind": "$niveles"},
            {"$group": {"_id": "$niveles.nivel_id", "intentos": {"$sum": 1},
                        "completados": {"$sum": {"$cond": ["$niveles.completado", 1, 0]}},
                        "precision": {"$avg": "$niveles.precision"}}},
            {"$lookup": {"from": "niveles", "localField": "_id", "foreignField": "_id", "as": "nivel"}},
            {"$unwind": "$nivel"},
            {"$sort": {"nivel.numero": 1}},
        ]
        filas = []
        for r in bd.partidas.aggregate(pipeline):
            filas.append({"Nivel": r["nivel"]["nombre"], "Intentos": r["intentos"],
                          "% completado": round(r["completados"] * 100 / r["intentos"], 1),
                          "Precisión promedio": round(r["precision"], 2)})
        st.dataframe(pd.DataFrame(filas), hide_index=True)
        ver_consulta("partidas", pipeline)

        #Cuantas S, A, B, C y D hay en todas las partidas
        st.subheader("Calificaciones")
        pipeline = [{"$group": {"_id": "$calificacion", "total": {"$sum": 1}}}, {"$sort": {"_id": 1}}]
        df = pd.DataFrame(list(bd.partidas.aggregate(pipeline)))
        if not df.empty:
            df = df.set_index("_id").reindex(["S", "A", "B", "C", "D"], fill_value=0).reset_index()
            st.plotly_chart(px.bar(df, x="_id", y="total", labels={"_id": "Calificación", "total": "Partidas"}, color_discrete_sequence=["#c9a24a"]))
        ver_consulta("partidas", pipeline)

        #Jugadores y puntaje por pais
        st.subheader("Por país")
        pipeline = [
            {"$match": {"pais": {"$exists": True}}},
            {"$group": {"_id": "$pais", "jugadores": {"$sum": 1}, "puntaje": {"$sum": "$estadisticas.puntaje_total"},
                        "precision": {"$avg": "$estadisticas.precision_promedio"}}},
            {"$sort": {"puntaje": -1}},
        ]
        df = pd.DataFrame(list(bd.usuarios.aggregate(pipeline)))
        if not df.empty:
            df = df.rename(columns={"_id": "País", "jugadores": "Jugadores", "puntaje": "Puntaje total", "precision": "Precisión promedio"})
            df["Precisión promedio"] = df["Precisión promedio"].round(2)
            st.plotly_chart(px.bar(df, x="País", y="Puntaje total", hover_data=["Jugadores", "Precisión promedio"], color_discrete_sequence=["#c9a24a"]))
        ver_consulta("usuarios", pipeline)
