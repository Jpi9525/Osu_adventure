# Osu Adventure - Base de datos (BDA)

Base de datos del videojuego **Osu Adventure: La mascara de la mala suerte** (proyecto de Graficacion).
Funciona como el servidor de osu: cuentas con perfil y estadisticas, partidas, rankings y mapas que suben los
creadores de la comunidad.

- **Motor:** MongoDB 8 (replica set de un nodo, con autenticacion)
- **Aplicacion:** Python + Streamlit
- **Juego:** rama `graficacion` de https://github.com/Jpi9525/Osu_adventure

## Modelo de datos

| Coleccion | Que guarda |
| --- | --- |
| `usuarios` | Las cuentas: nombre, contrasena cifrada (hash PBKDF2 + sal), rol, pais y las estadisticas del perfil |
| `niveles` | Los 3 niveles del modo historia |
| `mapas` | Los mapas de la comunidad: cancion, partitura (arreglo de notas), creador y estado (pendiente, aprobado, rechazado) |
| `partidas` | Cada partida: del modo historia (con sus niveles embebidos) o de un mapa (modo libre) |
| `audios` (GridFS) | Los archivos `.ogg` de los mapas, partidos en pedazos de 255 KB |

### Roles de la aplicacion (como en osu)

| Rol | Puede |
| --- | --- |
| Invitado | Ver el inicio, los perfiles y los mapas aprobados (y descargarlos). No guarda nada en linea |
| Jugador | Lo anterior + subir sus partidas y ver su historial |
| Creador de mapas | Lo anterior + subir mapas y borrar los suyos |
| Superadmin | Todo: aprobar o rechazar mapas, cambiar roles, borrar cuentas y editar los niveles |

Toda cuenta nueva es **jugador**; un superadmin la puede hacer creador.

### Seguridad en dos capas

1. **MongoDB**: autenticacion obligatoria y solo 2 usuarios tecnicos:
   - `admin_osu` (`root`): mantenimiento del servidor y correr los scripts.
   - `app_osu` (`rolApp`, propio): con el que se conectan Streamlit y el juego. Solo puede leer y escribir en las
     colecciones del juego; no puede borrar colecciones, cambiar validaciones ni crear usuarios.
2. **La aplicacion**: las cuentas de los jugadores viven en `usuarios`. La contrasena nunca se guarda: se guarda
   su hash PBKDF2-SHA256 (200 000 vueltas) con una sal al azar por cuenta. Bloqueo de 30 s tras 5 intentos
   fallidos y bitacora en `logs/app.log` (nunca con contrasenas).

### Transacciones

- **Guardar una partida**: insertar la partida, actualizar las estadisticas del perfil y sumar una jugada al mapa.
- **Borrar una cuenta**: la cuenta y todas sus partidas (MongoDB no tiene llaves foraneas).
- **Borrar un mapa**: el mapa y las partidas jugadas en el.
- **GridFS no acepta transacciones**, asi que al subir un mapa se usa una *compensacion*: si el mapa no se puede
  guardar, se borra el audio que ya se habia subido.

## Instalacion

```bash
git clone -b bda https://github.com/Jpi9525/Osu_adventure.git Osu_adventure_BDA
cd Osu_adventure_BDA
pip install -r requirements.txt
```

Ademas: MongoDB Community Server 8.x y mongosh (`winget install MongoDB.Shell`, luego abre una PowerShell nueva).

## Configuracion de MongoDB

Los comandos se corren desde la carpeta del proyecto. Donde dice `8.3` pon tu version
(`dir "C:\Program Files\MongoDB\Server"`).

### 1. Replica set de un nodo (para las transacciones)

En `C:\Program Files\MongoDB\Server\8.3\bin\mongod.cfg` (como administrador) agrega:

```yaml
replication:
  replSetName: rs0
```

`Restart-Service MongoDB` y despues, una sola vez:

```bash
mongosh "mongodb://localhost:27017/?directConnection=true" --eval "rs.initiate()"
```

### 2. El archivo .env

Copia `.env.example` como `.env` y cambia todas las contrasenas (minimo 8 caracteres).

### 3. Usuarios tecnicos y base

Si la autenticacion todavia no esta prendida:

```bash
mongosh "mongodb://localhost:27017/?replicaSet=rs0" scripts/02_seguridad.js
mongosh "mongodb://localhost:27017/?replicaSet=rs0" scripts/01_crear_bd.js
```

Si ya esta prendida, los mismos scripts con el usuario admin_osu (te pide la contrasena):

```bash
mongosh "mongodb://admin_osu@localhost:27017/?replicaSet=rs0&authSource=admin" scripts/02_seguridad.js
mongosh "mongodb://admin_osu@localhost:27017/?replicaSet=rs0&authSource=admin" scripts/01_crear_bd.js
```

### 4. Prender la autenticacion (solo la primera vez)

MongoDB exige un keyfile para la autenticacion en un replica set, aunque sea de un solo servidor:

```powershell
python scripts/generar_keyfile.py
Move-Item osu.key "C:\Program Files\MongoDB\Server\8.3\osu.key"
icacls "C:\Program Files\MongoDB\Server\8.3\osu.key" /reset
icacls "C:\Program Files\MongoDB\Server\8.3\osu.key" /grant "NETWORK SERVICE:R"
```

En `mongod.cfg` (2 espacios, sin tabuladores):

```yaml
security:
  authorization: enabled
  keyFile: C:\Program Files\MongoDB\Server\8.3\osu.key
```

`Restart-Service MongoDB`. Sin usuario, MongoDB ya no deja leer (`requires authentication`).

### 5. Datos de prueba

```bash
python scripts/03_datos_prueba.py --borrar
```

Crea la cuenta superadmin del `.env`, 3 creadores, 46 jugadores, 9 mapas (las 3 canciones del juego en 3
dificultades; 6 aprobados, 2 pendientes y 1 rechazado) y unas 330 partidas. Las cuentas de prueba usan la
contrasena `PASS_CUENTAS_PRUEBA` del `.env`. `--borrar` primero elimina todas las cuentas, mapas y partidas.

## Ejecucion

```bash
python -m streamlit run src/app.py
```

Entra con tu cuenta superadmin, crea una cuenta nueva o entra como invitado.

- **Mis partidas**: sube los JSON que el juego guarda en su carpeta `partidas/`. La aplicacion vuelve a calcular
  el puntaje con los contadores (no confia en el archivo) y solo deja subir partidas propias.
- **Subir mapa**: la cancion `.ogg`, su duracion y su partitura `.txt` (el mismo formato del juego); sin
  partitura, se genera una nota cada 2, 1 o medio beat segun la dificultad.
- **Mapas**: buscar (indice de texto), escuchar y descargar un `.zip` con `cancion.ogg` y `mapa.txt`.

## Puente con el juego

`scripts/puente.py` es lo que usa el juego (rama `graficacion`) para entrar con una cuenta y subir la partida al terminar.
El juego le manda el usuario y la contrasena por la entrada estandar y el puente usa las mismas funciones de `src/bd.py`
(`iniciar_sesion`, `leer_partida` y `registrar_partida`). Se puede probar a mano:

```
python scripts/puente.py verificar
```

y escribir el usuario y la contrasena en dos renglones. Contesta `OK rol` o `ERROR mensaje`.

## Modo libre del juego

En Mapas, "Descargar .zip" da una carpeta con `cancion.ogg` y `mapa.txt` (con el `mapa_id`) que se descomprime en `canciones/`
del juego. Las partidas del modo libre llegan por el puente o por "Mis partidas" y se validan con `leer_partida_libre`:
el mapa tiene que estar aprobado y no puede haber mas notas de las que tiene el mapa.

## Estructura

| Carpeta o archivo | Contenido |
| --- | --- |
| `src/app.py` | La pagina: inicio de sesion, menu segun el rol y cada pagina en su seccion |
| `src/bd.py` | Todo lo que habla con MongoDB: conexion, cuentas, partidas y mapas |
| `scripts/puente.py` | Lo que usa el juego para entrar con cuenta y subir la partida |
| `src/static/` | Las letras Cinzel y MedievalSharp (licencia SIL OFL) |
| `.streamlit/config.toml` | Tema oscuro y letras |
| `scripts/` | Crear la base, usuarios tecnicos, keyfile y datos de prueba |
| `data/canciones/` | Las canciones del juego (generadas con codigo a partir de obras de dominio publico) |
| `doc/` | Documento tecnico final (`DoctoFinalBDA_JPSG.pdf`), diagrama del modelo, arquitectura, flujo de una partida y diccionario de datos |

## Evidencias

El documento `doc/DoctoFinalBDA_JPSG.pdf` (seccion 5) tiene las capturas de cada pagina y las pruebas corridas en
mongosh con el usuario `app_osu`. Las principales:

| Prueba | Resultado |
| --- | --- |
| Insertar un usuario que no cumple el `$jsonSchema` | Error 121: Document failed validation |
| Insertar un usuario repetido | Error 11000: duplicate key (indice `usuario_unico`) |
| `explain` del historial de un jugador | `IXSCAN` con `historial_usuario`: solo revisa los documentos que regresa |
| `explain` de partidas con precision mayor a 95 | `COLLSCAN`: recorre las 321 partidas (no hay indice en `precision`) |
| `db.partidas.drop()` y `db.createUser()` con `app_osu` | `Unauthorized` |
| Cambio dentro de una transaccion y `abortTransaction()` | No queda nada guardado |

En la pagina, Rankings tiene el boton **Ver la consulta** que muestra el pipeline y el indice que uso MongoDB.

## Errores comunes

| Error | Causa | Solucion |
| --- | --- | --- |
| `security.keyFile is required when authorization is enabled with replica sets` | Falta el keyfile | Paso 4 |
| El servicio no arranca despues de editar `mongod.cfg` | Tabuladores, version equivocada en la ruta o el servicio no puede leer el keyfile | 2 espacios; revisa la version; corre los `icacls`; revisa `log\mongod.log` |
| `No se pudo conectar a MongoDB` en la pagina | Servicio apagado, o `MONGO_APP_USER` / `MONGO_APP_PASS` mal en el `.env` | Prende el servicio, revisa el `.env` y corre el paso 3 |
| `requires authentication` / `Unauthorized` | Sin usuario, o el rol no tiene ese permiso | Conectate con el usuario correcto |
| `mongosh` o `streamlit` no se reconoce | No esta en el PATH | Abre una PowerShell nueva; usa `python -m streamlit` |
| `Server selection timed out` | Servicio apagado o replica set sin iniciar | `Restart-Service MongoDB`; paso 1 |
