import os
import json
import time
import logging
import streamlit as st
import pandas as pd
from dotenv import load_dotenv
from pymongo import MongoClient
from pymongo.errors import ServerSelectionTimeoutError, OperationFailure, ConfigurationError
from registro import ErrorPartida, preparar_partida, registrar_partida   #la regla del puntaje y la transaccion

#Configurar la pagina
st.set_page_config(
    page_title = "Osu Adventure",
    layout = "wide",
    initial_sidebar_state = "expanded"
)

# 1.- CONFIGURACION Y BITACORA
#load_dotenv lee el archivo .env (donde estan el servidor y el nombre de la base).
#Las contrasenas NO estan en el codigo: quien entra escribe las suyas de MongoDB
load_dotenv()
HOST = os.getenv("MONGO_HOST", "localhost")
PUERTO = int(os.getenv("MONGO_PORT", "27017"))
NOMBRE_BD = os.getenv("MONGO_DB", "osu_adventure")
REPLICA = os.getenv("MONGO_REPLICA_SET", "rs0")

MAX_INTENTOS = 5        #despues de 5 contrasenas mal se bloquea el acceso
SEGUNDOS_BLOQUEO = 30

#La bitacora guarda los inicios de sesion (buenos y fallidos) y los errores. Nunca la contrasena
os.makedirs("logs", exist_ok=True)
logging.basicConfig(filename="logs/app.log", level=logging.INFO, encoding="utf-8",
                    format="%(asctime)s [%(levelname)s] %(message)s")
bitacora = logging.getLogger("osu_bd")

#Rol de MongoDB -> rol de la aplicacion (decide que se muestra en el menu)
ROLES_APP = {"dbOwner": "admin", "read": "analista", "rolJuego": "juego", "rolCreador": "creador"}

#Paginas que ve cada rol (se van llenando en los siguientes commits)
PAGINAS = {
    "admin": ["Inicio", "Rankings", "Perfil de jugador", "Subir partida", "Canciones", "Administracion"],
    "analista": ["Inicio", "Rankings", "Perfil de jugador"],
    "juego": ["Inicio", "Subir partida", "Descargar canciones"],
    "creador": ["Inicio", "Canciones"],
}

# 2.- CONEXION A MONGODB
#MongoDB es quien revisa el usuario y la contrasena: si estan mal regresa el codigo 18.
#Despues connectionStatus nos dice con que rol entro
def conectar(usuario, clave):
    try:
        #authSource: la base donde vive el usuario. serverSelectionTimeoutMS: si en 3 s no responde, falla
        cliente = MongoClient(HOST, PUERTO, username=usuario, password=clave, authSource=NOMBRE_BD,
                              replicaset=REPLICA, serverSelectionTimeoutMS=3000)
        estado = cliente[NOMBRE_BD].command("connectionStatus")
    except ServerSelectionTimeoutError:
        bitacora.error("No se pudo conectar a %s:%s", HOST, PUERTO)
        return None, "No se pudo conectar a MongoDB. Revisa que el servicio este prendido."
    except OperationFailure as error:
        if error.code == 18:   #AuthenticationFailed
            bitacora.warning("Inicio de sesion fallido: %s", usuario)
            return None, "Usuario o contraseña incorrectos."
        bitacora.error("MongoDB rechazo la conexion: %s", error)
        return None, f"MongoDB rechazó la conexión (código {error.code})."
    except ConfigurationError:
        return None, "La configuración del archivo .env no es válida."

    #De todos los roles del usuario, buscamos el que es de la aplicacion
    rol = None
    for r in estado["authInfo"]["authenticatedUserRoles"]:
        if r["role"] in ROLES_APP and r["db"] == NOMBRE_BD:
            rol = ROLES_APP[r["role"]]

    if rol is None:
        cliente.close()
        return None, "Ese usuario no tiene permisos en la aplicación."

    bitacora.info("Inicio de sesion: %s (rol %s)", usuario, rol)
    return {"cliente": cliente, "usuario": usuario, "rol": rol}, None

# 3.- PANTALLA DE ACCESO
#st.session_state guarda los datos entre reejecuciones de la app.
#Mientras no exista la llave "sesion" solo se muestra el login y st.stop() detiene el resto del archivo
if "intentos" not in st.session_state:
    st.session_state["intentos"] = 0
    st.session_state["bloqueado_hasta"] = 0.0

if "sesion" not in st.session_state:
    st.title("Osu Adventure")
    st.subheader("Acceso a la base de datos")

    faltan = st.session_state["bloqueado_hasta"] - time.time()
    if faltan > 0:
        st.error(f"Demasiados intentos fallidos. Espera {int(faltan) + 1} segundos.")
        st.stop()

    with st.form("acceso"):
        usuario = st.text_input("Usuario")
        clave = st.text_input("Contraseña", type="password")
        entrar = st.form_submit_button("Ingresar")

    if entrar:
        sesion, error = conectar(usuario.strip(), clave)
        if error:
            st.session_state["intentos"] += 1
            if st.session_state["intentos"] >= MAX_INTENTOS:
                st.session_state["bloqueado_hasta"] = time.time() + SEGUNDOS_BLOQUEO
                st.session_state["intentos"] = 0
            st.error(error)
        else:
            st.session_state["sesion"] = sesion
            st.session_state["intentos"] = 0
            st.rerun()   #Recarga la app, ahora ya con la sesion iniciada

    st.stop()

#Datos de la sesion: se usan en toda la app
sesion = st.session_state["sesion"]
cliente = sesion["cliente"]
bd = cliente[NOMBRE_BD]
usuario = sesion["usuario"]
rol = sesion["rol"]

# 4.- BARRA LATERAL CON LOS DATOS DE LA SESION
with st.sidebar:
    st.header("Acceso")
    st.write(f"**Usuario:** {usuario}")
    st.write(f"**Rol:** {rol}")
    pagina = st.radio("Menú", PAGINAS[rol])

    if st.button("Cerrar sesión"):
        cliente.close()
        bitacora.info("Cierre de sesion: %s", usuario)
        del st.session_state["sesion"]
        st.rerun()

# 5.- INICIO
if pagina == "Inicio":
    st.subheader("Osu Adventure: base de datos")
    st.caption(f"Sesión iniciada como {usuario} — rol {rol}")

    #Cuantos documentos tiene cada coleccion.
    #Si el rol no puede leer una coleccion, MongoDB la rechaza con el codigo 13 (Unauthorized)
    filas = []
    for coleccion in ["jugadores", "niveles", "partidas", "canciones"]:
        try:
            filas.append({"Colección": coleccion, "Documentos": str(bd[coleccion].count_documents({}))})
        except OperationFailure as error:
            if error.code == 13:
                filas.append({"Colección": coleccion, "Documentos": "sin permiso"})
            else:
                st.error(f"Error al leer {coleccion}: {error}")
    st.dataframe(pd.DataFrame(filas), hide_index=True)

    #Lo que este usuario puede hacer segun MongoDB (principio de minimo privilegio)
    st.subheader("Permisos de este usuario")
    estado = bd.command("connectionStatus", showPrivileges=True)
    permisos = []
    for p in estado["authInfo"]["authenticatedUserPrivileges"]:
        recurso = p["resource"]
        if recurso.get("db") != NOMBRE_BD or recurso.get("collection", "").startswith("system."):
            continue
        permisos.append({"Colección": recurso.get("collection") or "(todas)", "Acciones": ", ".join(sorted(p["actions"]))})
    st.dataframe(pd.DataFrame(permisos), hide_index=True)

# 6.- SUBIR PARTIDA
#El juego guarda cada partida en partidas/partida_<nombre>_<fecha>.json. Aqui se sube ese archivo:
#se revisa, se recalcula el puntaje y se guarda con una transaccion (ver registro.py)
elif pagina == "Subir partida":
    st.subheader("Subir partida del juego")
    st.caption("Los archivos están en la carpeta partidas/ del juego.")

    archivos = st.file_uploader("Archivos JSON de partidas", type="json", accept_multiple_files=True)

    if archivos:
        niveles_validos = {n["_id"] for n in bd.niveles.find({}, {"_id": 1})}
        listas = []
        for archivo in archivos:
            #a) Leer y revisar cada archivo antes de guardar nada
            try:
                datos = json.load(archivo)
                jugador, partida = preparar_partida(datos, niveles_validos)
            except json.JSONDecodeError:
                st.error(f"{archivo.name}: no es un JSON válido.")
                continue
            except (ErrorPartida, KeyError, ValueError) as error:
                st.error(f"{archivo.name}: {error}")
                continue

            #b) Vista previa: el puntaje y la precision ya vienen recalculados
            st.write(f"**{archivo.name}** — {jugador}, {partida['resultado']}, "
                     f"{partida['puntaje_total']} puntos ({partida['precision']} %), {partida['duracion_seg']:.0f} s")
            st.dataframe(pd.DataFrame(partida["niveles"]), hide_index=True)
            listas.append((archivo.name, jugador, partida))

        #c) Guardar: cada partida en su propia transaccion
        if listas and st.button(f"Guardar {len(listas)} partida(s)"):
            for nombre, jugador, partida in listas:
                try:
                    partida_id, es_nuevo = registrar_partida(cliente, bd, jugador, partida)
                    extra = " (jugador nuevo)" if es_nuevo else ""
                    st.success(f"{nombre}: guardada{extra}.")
                    bitacora.info("Partida %s guardada por %s", partida_id, usuario)
                except ErrorPartida as error:
                    st.error(f"{nombre}: {error}")

# 7.- PAGINAS QUE SIGUEN (siguientes commits)
else:
    st.subheader(pagina)
    st.info("Esta página se agrega en los siguientes commits.")
