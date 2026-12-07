#Genera el keyfile que MongoDB pide para prender la autenticacion en un replica set
#(aunque sea de un solo servidor, MongoDB exige el keyfile: "security.keyFile is required when
#authorization is enabled with replica sets")
#
#Uso: python scripts/generar_keyfile.py
#Crea el archivo osu.key en la carpeta actual. Luego hay que moverlo a la carpeta de MongoDB (ver README)

import base64
import os
import stat

RUTA = "osu.key"

#756 bytes al azar en base64 = 1008 caracteres (el maximo que acepta MongoDB es 1024)
clave = base64.b64encode(os.urandom(756)).decode("ascii")
with open(RUTA, "w", newline="\n") as archivo:
    archivo.write(clave)

#En Linux/Mac MongoDB exige que solo el dueno pueda leerlo (chmod 400). En Windows no aplica
try:
    os.chmod(RUTA, stat.S_IRUSR)
except OSError:
    pass

print(f"Listo: {RUTA} ({len(clave)} caracteres). NO lo subas a GitHub (ya esta en el .gitignore)")
