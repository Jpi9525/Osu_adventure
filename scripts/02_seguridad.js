//Paso 2: seguridad. Crea los roles y los usuarios de la base osu_adventure
//Uso (desde la carpeta del proyecto, con la autenticacion TODAVIA apagada):
//    mongosh "mongodb://localhost:27017/?replicaSet=rs0" scripts/02_seguridad.js
//
//Las contrasenas NO estan aqui: se leen del archivo .env (que no se sube a GitHub).
//Se puede correr las veces que sea: si un rol o usuario ya existe, lo actualiza.
//Despues de correrlo hay que prender la autenticacion (ver README, seccion Seguridad).

const fs = require("fs");

//Lee el .env a mano (mongosh no lo carga solo): cada renglon CLAVE=valor
function leerEnv(ruta)
{
    const valores = {};
    if (!fs.existsSync(ruta))
    {
        print("No existe " + ruta + ". Copia .env.example como .env y pon las contrasenas");
        quit(1);
    }
    for (const renglon of fs.readFileSync(ruta, "utf8").split(/\r?\n/))
    {
        const limpio = renglon.trim();
        if (limpio === "" || limpio.startsWith("#") || !limpio.includes("=")) continue;
        const i = limpio.indexOf("=");
        valores[limpio.slice(0, i).trim()] = limpio.slice(i + 1).trim();
    }
    return valores;
}

const env = leerEnv(".env");
const NOMBRE_BD = env.MONGO_DB || "osu_adventure";
const bd = db.getSiblingDB(NOMBRE_BD);
const admin = db.getSiblingDB("admin");

//Revisa que la contrasena exista y no sea la de ejemplo
function contrasena(clave)
{
    const valor = env[clave];
    if (!valor || valor.startsWith("cambia"))
    {
        print("Falta poner " + clave + " en el .env (no puede ser la de ejemplo)");
        quit(1);
    }
    if (valor.length < 8)
    {
        print(clave + " debe tener al menos 8 caracteres");
        quit(1);
    }
    return valor;
}

//Crea el rol o, si ya existe, le pone estos privilegios (asi el script se puede volver a correr)
function crearOActualizarRol(nombre, privilegios, roles)
{
    const existe = bd.getRole(nombre) !== null;
    if (existe) bd.updateRole(nombre, {privileges: privilegios, roles: roles});
    else bd.createRole({role: nombre, privileges: privilegios, roles: roles});
    print((existe ? "Rol actualizado: " : "Rol creado: ") + nombre);
}

function crearOActualizarUsuario(base, usuario, clave, roles)
{
    const existe = base.getUser(usuario) !== null;
    if (existe) base.updateUser(usuario, {pwd: clave, roles: roles});
    else base.createUser({user: usuario, pwd: clave, roles: roles});
    print((existe ? "Usuario actualizado: " : "Usuario creado: ") + usuario + " (" + roles.map(r => r.role || r).join(", ") + ")");
}

//Un privilegio = sobre que coleccion + que acciones se permiten
function permiso(coleccion, acciones)
{
    return {resource: {db: NOMBRE_BD, collection: coleccion}, actions: acciones};
}


//1.- Roles personalizados (principio de minimo privilegio: cada quien solo puede lo que necesita)

//El juego: sube partidas y crea o actualiza al jugador. Lee niveles y descarga canciones del free play.
//No puede borrar nada ni tocar el catalogo de niveles o canciones
crearOActualizarRol("rolJuego", [
    permiso("jugadores", ["find", "insert", "update"]),
    permiso("partidas", ["find", "insert"]),
    permiso("niveles", ["find"]),
    permiso("canciones", ["find", "update"]), //update solo para sumar descargas
    permiso("audios.files", ["find"]),
    permiso("audios.chunks", ["find"])
], []);

//El creador: sube canciones nuevas al free play (la cancion y su audio en GridFS). No ve partidas ni jugadores
crearOActualizarRol("rolCreador", [
    permiso("canciones", ["find", "insert", "update", "remove"]),
    permiso("audios.files", ["find", "insert", "update", "remove", "createIndex"]),
    permiso("audios.chunks", ["find", "insert", "update", "remove", "createIndex"]),
    permiso("niveles", ["find"])
], []);

//El analista: solo lectura de todo (consultas, rankings, estadisticas). Usa el rol que ya trae MongoDB
//(read) sobre esta base, por eso no hace falta uno personalizado


//2.- Usuarios

//El administrador del servidor (root) vive en la base admin. Solo para mantenimiento, no para la app
crearOActualizarUsuario(admin, env.MONGO_ROOT_USER || "root_osu", contrasena("MONGO_ROOT_PASS"), [{role: "root", db: "admin"}]);

//Los usuarios de la aplicacion viven en osu_adventure (authSource = osu_adventure)
crearOActualizarUsuario(bd, env.MONGO_ADMIN_USER || "admin_osu", contrasena("MONGO_ADMIN_PASS"), [{role: "dbOwner", db: NOMBRE_BD}]);
crearOActualizarUsuario(bd, env.MONGO_ANALISTA_USER || "analista_osu", contrasena("MONGO_ANALISTA_PASS"), [{role: "read", db: NOMBRE_BD}]);
crearOActualizarUsuario(bd, env.MONGO_JUEGO_USER || "juego_osu", contrasena("MONGO_JUEGO_PASS"), [{role: "rolJuego", db: NOMBRE_BD}]);
crearOActualizarUsuario(bd, env.MONGO_CREADOR_USER || "creador_osu", contrasena("MONGO_CREADOR_PASS"), [{role: "rolCreador", db: NOMBRE_BD}]);

print("");
print("Listo. Ahora prende la autenticacion (README, seccion Seguridad) y reinicia el servicio de MongoDB");
