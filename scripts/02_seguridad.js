//Usuarios de MongoDB: admin_osu (todo) y app_osu (lo usa la pagina)
//Las cuentas de los jugadores NO son usuarios de MongoDB, esas viven en la coleccion usuarios
//Antes de prender la autenticacion:
//    mongosh "mongodb://localhost:27017/?replicaSet=rs0" scripts/02_seguridad.js
//Ya prendida:
//    mongosh "mongodb://admin_osu@localhost:27017/?replicaSet=rs0&authSource=admin" scripts/02_seguridad.js

const fs = require("fs");

//Leer las contrasenas del .env
if (!fs.existsSync(".env"))
{
    print("No existe el .env, copia .env.example como .env");
    quit(1);
}
const env = {};
for (const renglon of fs.readFileSync(".env", "utf8").split(/\r?\n/))
{
    const limpio = renglon.trim().replace(/^﻿/, ""); //el Bloc de notas a veces pone un BOM
    if (limpio === "" || limpio.startsWith("#") || !limpio.includes("=")) continue;
    const i = limpio.indexOf("=");
    env[limpio.slice(0, i).trim()] = limpio.slice(i + 1).trim();
}

function contrasena(clave)
{
    const valor = env[clave];
    if (!valor || valor.startsWith("cambia") || valor.length < 8)
    {
        print("Pon " + clave + " en el .env (minimo 8 caracteres)");
        quit(1);
    }
    return valor;
}

const NOMBRE_BD = env.MONGO_DB || "osu_adventure";
const bd = db.getSiblingDB(NOMBRE_BD);
const admin = db.getSiblingDB("admin");
const USUARIO_ADMIN = env.MONGO_ADMIN_USER || "admin_osu";
const USUARIO_APP = env.MONGO_APP_USER || "app_osu";


// 1.- ROL DE LA APP
//Solo leer y escribir en las colecciones del juego. No puede borrar colecciones ni crear usuarios
const acciones = ["find", "insert", "update", "remove"];
const privilegios = [
    {resource: {db: NOMBRE_BD, collection: "usuarios"}, actions: acciones},
    {resource: {db: NOMBRE_BD, collection: "niveles"}, actions: acciones},
    {resource: {db: NOMBRE_BD, collection: "mapas"}, actions: acciones},
    {resource: {db: NOMBRE_BD, collection: "partidas"}, actions: acciones},
    {resource: {db: NOMBRE_BD, collection: "audios.files"}, actions: acciones.concat(["createIndex"])}, //GridFS crea sus indices
    {resource: {db: NOMBRE_BD, collection: "audios.chunks"}, actions: acciones.concat(["createIndex"])}
];
if (bd.getRole("rolApp") === null)
{
    bd.createRole({role: "rolApp", privileges: privilegios, roles: []});
}
else
{
    bd.updateRole("rolApp", {privileges: privilegios, roles: []});
}
print("rolApp listo");


// 2.- USUARIOS
//admin_osu vive en la base admin y tiene root
if (admin.getUser(USUARIO_ADMIN) === null)
{
    admin.createUser({user: USUARIO_ADMIN, pwd: contrasena("MONGO_ADMIN_PASS"), roles: [{role: "root", db: "admin"}]});
}
else
{
    admin.updateUser(USUARIO_ADMIN, {pwd: contrasena("MONGO_ADMIN_PASS"), roles: [{role: "root", db: "admin"}]});
}
print("Usuario listo: " + USUARIO_ADMIN + " (root)");

if (bd.getUser(USUARIO_APP) === null)
{
    bd.createUser({user: USUARIO_APP, pwd: contrasena("MONGO_APP_PASS"), roles: [{role: "rolApp", db: NOMBRE_BD}]});
}
else
{
    bd.updateUser(USUARIO_APP, {pwd: contrasena("MONGO_APP_PASS"), roles: [{role: "rolApp", db: NOMBRE_BD}]});
}
print("Usuario listo: " + USUARIO_APP + " (rolApp)");


// 3.- BORRAR LO VIEJO
//Usuarios y roles de las versiones anteriores (el admin_osu viejo vivia en osu_adventure, es otro)
["admin_osu", "analista_osu", "juego_osu", "creador_osu"].forEach(u => {
    if (bd.getUser(u) !== null)
    {
        bd.dropUser(u);
        print("Usuario viejo borrado: " + u);
    }
});
["rolJuego", "rolCreador"].forEach(r => {
    if (bd.getRole(r) !== null)
    {
        bd.dropRole(r);
        print("Rol viejo borrado: " + r);
    }
});
//root_osu al final porque puede ser con el que se esta corriendo esto
if (USUARIO_ADMIN !== "root_osu" && admin.getUser("root_osu") !== null)
{
    admin.dropUser("root_osu");
    print("Usuario viejo borrado: root_osu, ahora entra con " + USUARIO_ADMIN);
}

print("Listo");
