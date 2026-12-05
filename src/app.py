#Osu Adventure - Base de datos
#Punto de entrada de la aplicacion de Streamlit
#Para correrla: streamlit run src/app.py

import os

import streamlit as st
from dotenv import load_dotenv
from pymongo import MongoClient
from pymongo.errors import ServerSelectionTimeoutError

#Lee el archivo .env y pone sus valores como variables de entorno
load_dotenv()

st.set_page_config(page_title="Osu Adventure - BD", page_icon="🎵", layout="wide")

st.title("Osu Adventure")
st.caption("La mascara de la mala suerte - base de datos de partidas y canciones")

#Prueba rapida de que MongoDB esta prendido.
#Por ahora sin usuario ni contrasena (la autenticacion se activa en el commit 3)
host = os.getenv("MONGO_HOST", "localhost")
puerto = int(os.getenv("MONGO_PORT", "27017"))

try:
    #serverSelectionTimeoutMS: si en 3 segundos no responde, falla (si no, se queda esperando 30 s)
    cliente = MongoClient(host, puerto, serverSelectionTimeoutMS=3000)
    cliente.admin.command("ping") #el comando mas simple: responde {ok: 1} si el servidor esta vivo
    version = cliente.server_info()["version"]
    st.success(f"Conectado a MongoDB {version} en {host}:{puerto}")
    cliente.close() #cerramos la conexion, no la volvemos a usar en esta prueba
except ServerSelectionTimeoutError:
    st.error(f"No se pudo conectar a MongoDB en {host}:{puerto}. Revisa que el servicio este prendido.")
