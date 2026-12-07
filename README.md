# Osu Adventure - Base de datos (BDA)

Base de datos del videojuego **Osu Adventure: La mascara de la mala suerte** (proyecto de Graficacion).
Guarda las partidas que exporta el juego, los puntajes por nivel, los rankings y la biblioteca de canciones del modo free play.

- **Motor:** MongoDB (replica set de un nodo, con autenticacion y roles)
- **Aplicacion:** Python + Streamlit
- **Juego:** https://github.com/Jpi9525/Osu_adventure

## Clonacion

El proyecto vive en la rama `bda` del repositorio del juego:

```bash
git clone -b bda https://github.com/Jpi9525/Osu_adventure.git Osu_adventure_BDA
cd Osu_adventure_BDA
```

## Dependencias

- MongoDB Community Server 8.x
- mongosh (se instala aparte: `winget install MongoDB.Shell`, luego abre una PowerShell nueva)
- Python 3.11 o superior

```bash
pip install -r requirements.txt
```

## Configuracion de MongoDB

Los pasos van en orden. Los comandos de `mongosh` se corren desde la carpeta del proyecto.

En los comandos aparece la version `8.3`: cambiala por la tuya. Para saberla:

```powershell
dir "C:\Program Files\MongoDB\Server"
```

### 1. Replica set de un nodo (para las transacciones)

Abre `C:\Program Files\MongoDB\Server\8.3\bin\mongod.cfg` como administrador y agrega:

```yaml
replication:
  replSetName: rs0
```

Reinicia el servicio (PowerShell como administrador): `Restart-Service MongoDB`. Luego inicia el replica set una sola vez:

```bash
mongosh "mongodb://localhost:27017/?directConnection=true" --eval "rs.initiate()"
```

### 2. Crear la base

```bash
mongosh "mongodb://localhost:27017/?replicaSet=rs0" scripts/01_crear_bd.js
```

### 3. Seguridad: usuarios, roles y autenticacion

**a)** Copia `.env.example` como `.env` y cambia todas las contrasenas (minimo 8 caracteres). El `.env` no se sube a GitHub.

**b)** Crea los roles y usuarios (todavia sin autenticacion):

```bash
mongosh "mongodb://localhost:27017/?replicaSet=rs0" scripts/02_seguridad.js
```

**c)** Genera el keyfile. MongoDB lo exige para prender la autenticacion en un replica set, aunque sea de un solo servidor:

```bash
python scripts/generar_keyfile.py
```

Muevelo a la carpeta de MongoDB y dale permiso de lectura al servicio (PowerShell como administrador).
Sin el permiso, el servicio no arranca porque no puede leer el archivo:

```powershell
Move-Item osu.key "C:\Program Files\MongoDB\Server\8.3\osu.key"
icacls "C:\Program Files\MongoDB\Server\8.3\osu.key" /reset
icacls "C:\Program Files\MongoDB\Server\8.3\osu.key" /grant "NETWORK SERVICE:R"
```

**d)** En `mongod.cfg` agrega (con espacios, no tabuladores):

```yaml
security:
  authorization: enabled
  keyFile: C:\Program Files\MongoDB\Server\8.3\osu.key
```

**e)** Reinicia el servicio: `Restart-Service MongoDB`.

**f)** Comprueba. Sin usuario MongoDB ya no deja leer:

```bash
mongosh "mongodb://localhost:27017/osu_adventure?replicaSet=rs0" --eval "db.jugadores.countDocuments()"
# MongoServerError: ... requires authentication
```

Con usuario (pide la contrasena):

```bash
mongosh "mongodb://analista_osu@localhost:27017/osu_adventure?replicaSet=rs0"
```

Desde aqui los scripts se corren con el usuario root:

```bash
mongosh "mongodb://root_osu@localhost:27017/?replicaSet=rs0&authSource=admin" scripts/01_crear_bd.js
```

En Compass: `mongodb://admin_osu@localhost:27017/osu_adventure?replicaSet=rs0`

### 4. Datos de prueba

Llena la base con 50 jugadores y unas 370 partidas inventadas (siguen las reglas del juego) para que los rankings
y estadisticas tengan datos. Usa el usuario admin del `.env` y la misma transaccion que la aplicacion:

```bash
python scripts/03_datos_prueba.py --borrar
```

`--borrar` primero elimina todas las partidas y jugadores. Sin `--borrar` solo agrega.

### Roles

| Usuario | Rol | Puede | No puede |
| --- | --- | --- | --- |
| `root_osu` | `root` (base admin) | Todo el servidor (mantenimiento) | No se usa en la aplicacion |
| `admin_osu` | `dbOwner` | Crear, editar y borrar en `osu_adventure` | Tocar otras bases |
| `analista_osu` | `read` | Consultar todo: rankings, perfiles, estadisticas | Insertar, editar o borrar |
| `juego_osu` | `rolJuego` (propio) | Subir partidas, crear y actualizar jugadores, leer niveles, descargar canciones | Borrar, cambiar niveles o canciones |
| `creador_osu` | `rolCreador` (propio) | Subir, editar y borrar canciones y sus audios (GridFS) | Ver jugadores o partidas |

### Medidas de seguridad

- **Autenticacion obligatoria** (`security.authorization`) y **keyfile** entre los miembros del replica set.
- **Roles con minimo privilegio**: cada usuario solo tiene las acciones que necesita. Si intenta otra, MongoDB responde `Unauthorized` (codigo 13).
- **Sin contrasenas en el codigo**: estan solo en el `.env`, que esta en el `.gitignore` (igual que `osu.key`).
- **Login en la aplicacion con los usuarios de MongoDB**: Streamlit no guarda contrasenas; MongoDB las revisa. El campo de contrasena se ve con puntos.
- **Bloqueo tras 5 intentos fallidos** durante 30 segundos.
- **Bitacora** en `logs/app.log`: inicios de sesion buenos y fallidos y errores de conexion (nunca la contrasena).
- **Validacion de documentos** con `$jsonSchema` (`validationAction: error`): MongoDB rechaza documentos mal formados (codigo 121).

### Errores comunes

| Error | Causa | Solucion |
| --- | --- | --- |
| `security.keyFile is required when authorization is enabled with replica sets` | Falta el keyfile | Pasos 3c y 3d |
| El servicio no arranca despues de editar `mongod.cfg` | Tabuladores en el YAML, la version equivocada en la ruta del keyfile, o el servicio no puede leer el keyfile | Usa 2 espacios; revisa que la ruta tenga tu version; corre los `icacls` del paso 3c; revisa `log\mongod.log` |
| `mongosh` o `streamlit` no se reconoce | No esta en el PATH | Abre una PowerShell nueva; para Streamlit usa `python -m streamlit` |
| `Authentication failed` | Usuario o contrasena mal, o `authSource` equivocado | Los usuarios de la app viven en `osu_adventure`; root en `admin` |
| `requires authentication` / `Unauthorized` | Sin usuario, o el rol no tiene ese permiso | Conectate con el usuario correcto |
| `Server selection timed out` | Servicio apagado o replica set sin iniciar | `Restart-Service MongoDB`; paso 1 |

## Ejecucion

1. Configura MongoDB (seccion anterior).
2. Corre la aplicacion e inicia sesion con alguno de los usuarios:

```bash
python -m streamlit run src/app.py
```

### Subir partidas del juego

El juego guarda cada partida en su carpeta `partidas/` como `partida_<nombre>_<fecha>.json`.
Entra con `juego_osu` (o `admin_osu`), abre **Subir partida** y elige uno o varios archivos.

- La aplicacion **vuelve a calcular** el puntaje, la precision y la calificacion con los contadores de cada nivel
  (no confia en los numeros del archivo).
- Cada partida se guarda en una **transaccion**: buscar o crear al jugador, insertar la partida y actualizar sus
  estadisticas. Si algo falla, MongoDB deshace todo.

## Estructura

| Carpeta | Contenido |
| --- | --- |
| `src/app.py` | Aplicacion de Streamlit (login, paginas por rol) |
| `src/registro.py` | Regla del puntaje y la transaccion que guarda una partida |
| `scripts/` | Creacion de la base, usuarios y roles, keyfile, datos de prueba |
| `data/` | Generador de datos sinteticos y partidas de ejemplo del juego |
| `doc/` | Documento final, diagramas y diccionario de datos |

## Evidencias

_(Pendiente: capturas de la aplicacion y de las consultas.)_
