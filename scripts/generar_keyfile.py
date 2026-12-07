#Genera el osu.key que MongoDB pide para la autenticacion en un replica set
#python scripts/generar_keyfile.py

import base64
import os

#756 bytes al azar = 1008 caracteres en base64 (maximo 1024)
clave = base64.b64encode(os.urandom(756)).decode()
with open("osu.key", "w", newline="\n") as archivo:
    archivo.write(clave)

print("Listo: osu.key, no lo subas a GitHub")
