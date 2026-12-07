//Crea la base osu_adventure con sus colecciones, validaciones e indices
//mongosh "mongodb://admin_osu@localhost:27017/?replicaSet=rs0&authSource=admin" scripts/01_crear_bd.js

const bd = db.getSiblingDB("osu_adventure");

//Borrar la version vieja (jugadores y canciones)
if (bd.getCollectionNames().includes("jugadores"))
{
    ["jugadores", "canciones", "partidas"].forEach(c => bd.getCollection(c).drop());
}

//Si la coleccion ya existe solo le cambia la validacion
function crearOActualizar(nombre, esquema)
{
    if (bd.getCollectionNames().includes(nombre))
    {
        bd.runCommand({collMod: nombre, validator: {$jsonSchema: esquema}, validationLevel: "strict", validationAction: "error"});
        print("Validacion actualizada: " + nombre);
    }
    else
    {
        bd.createCollection(nombre, {validator: {$jsonSchema: esquema}, validationLevel: "strict", validationAction: "error"});
        print("Coleccion creada: " + nombre);
    }
}

//Tipos que se repiten
const ENTERO_POSITIVO = {bsonType: ["int", "long"], minimum: 0};
const NUMERO_POSITIVO = {bsonType: "number", minimum: 0};
const PORCENTAJE = {bsonType: "number", minimum: 0, maximum: 100};
const CALIFICACION = {enum: ["S", "A", "B", "C", "D"]};
const DIFICULTAD = {enum: ["facil", "normal", "dificil"]};


// 1.- USUARIOS
//Las cuentas con su hash, su sal y sus estadisticas
crearOActualizar("usuarios", {
    bsonType: "object",
    required: ["usuario", "clave_hash", "clave_sal", "rol", "fecha_registro", "estadisticas"],
    properties: {
        usuario: {bsonType: "string", minLength: 3, maxLength: 20, pattern: "^[A-Za-z0-9_]+$"},
        clave_hash: {bsonType: "string", minLength: 64, maxLength: 64},
        clave_sal: {bsonType: "string", minLength: 32, maxLength: 32},
        rol: {enum: ["jugador", "creador", "superadmin"]},
        pais: {bsonType: "string", minLength: 2, maxLength: 2},
        fecha_registro: {bsonType: "date"},
        ultimo_acceso: {bsonType: "date"},
        estadisticas: {
            bsonType: "object",
            required: ["partidas", "victorias", "derrotas", "puntaje_total", "mejor_puntaje", "precision_promedio",
                       "tiempo_jugado_seg", "calificaciones"],
            properties: {
                partidas: ENTERO_POSITIVO,
                victorias: ENTERO_POSITIVO,
                derrotas: ENTERO_POSITIVO,
                puntaje_total: ENTERO_POSITIVO,
                mejor_puntaje: ENTERO_POSITIVO,
                mejor_tiempo_seg: {bsonType: ["double", "int", "null"]},
                precision_promedio: PORCENTAJE,
                tiempo_jugado_seg: NUMERO_POSITIVO,
                calificaciones: {
                    bsonType: "object",
                    required: ["S", "A", "B", "C", "D"],
                    properties: {S: ENTERO_POSITIVO, A: ENTERO_POSITIVO, B: ENTERO_POSITIVO, C: ENTERO_POSITIVO, D: ENTERO_POSITIVO}
                }
            }
        }
    }
});

// 2.- NIVELES
//Los niveles del modo historia, el _id es el mismo nombre que usa el juego
crearOActualizar("niveles", {
    bsonType: "object",
    required: ["_id", "numero", "nombre", "enemigo", "bpm", "num_notas", "dificultad"],
    properties: {
        _id: {bsonType: "string", minLength: 1},
        numero: ENTERO_POSITIVO,
        nombre: {bsonType: "string", minLength: 1},
        enemigo: {bsonType: "string", minLength: 1},
        bpm: {bsonType: "number", minimum: 30, maximum: 300},
        num_notas: {bsonType: ["int", "long"], minimum: 1},
        cancion: {bsonType: "string"},
        dificultad: DIFICULTAD
    }
});

// 3.- MAPAS
//Los que suben los creadores, con sus notas y el id de su audio en GridFS
crearOActualizar("mapas", {
    bsonType: "object",
    required: ["titulo", "artista", "creador_id", "estado", "bpm", "desfase", "duracion_seg", "dificultad",
               "licencia", "notas", "num_notas", "audio_id", "fecha_subida", "descargas", "jugadas"],
    properties: {
        titulo: {bsonType: "string", minLength: 1, maxLength: 80},
        artista: {bsonType: "string", minLength: 1, maxLength: 80},
        creador_id: {bsonType: "objectId"},
        estado: {enum: ["pendiente", "aprobado", "rechazado"]},
        motivo_rechazo: {bsonType: "string"},
        revisado_por: {bsonType: "objectId"},
        fecha_revision: {bsonType: "date"},
        bpm: {bsonType: "number", minimum: 30, maximum: 300},
        desfase: {bsonType: "number", minimum: 0},
        duracion_seg: {bsonType: "number", minimum: 5, maximum: 600},
        dificultad: DIFICULTAD,
        licencia: {enum: ["CC0", "CC-BY", "CC-BY-SA", "dominio_publico", "propia"]},
        notas: {
            bsonType: "array", minItems: 1,
            items: {
                bsonType: "object",
                required: ["t", "x", "y"],
                properties: {
                    t: {bsonType: "number", minimum: 0},
                    x: {bsonType: "number", minimum: 555, maximum: 1105}, //area de ritmo del juego
                    y: {bsonType: "number", minimum: 175, maximum: 545}
                }
            }
        },
        num_notas: {bsonType: ["int", "long"], minimum: 1},
        audio_id: {bsonType: "objectId"},
        fecha_subida: {bsonType: "date"},
        descargas: ENTERO_POSITIVO,
        jugadas: ENTERO_POSITIVO,
        etiquetas: {bsonType: "array", items: {bsonType: "string"}}
    }
});

// 4.- PARTIDAS
//Puede ser de historia (con sus niveles) o libre (con su mapa), por eso el oneOf
const RESULTADO_NIVEL = {
    bsonType: "object",
    required: ["nivel_id", "perfectos", "buenos", "fallos", "puntaje", "precision", "calificacion", "tiempo_seg", "completado"],
    properties: {
        nivel_id: {bsonType: "string", minLength: 1},
        perfectos: ENTERO_POSITIVO,
        buenos: ENTERO_POSITIVO,
        fallos: ENTERO_POSITIVO,
        puntaje: ENTERO_POSITIVO,
        precision: PORCENTAJE,
        calificacion: CALIFICACION,
        tiempo_seg: NUMERO_POSITIVO,
        completado: {bsonType: "bool"}
    }
};

crearOActualizar("partidas", {
    bsonType: "object",
    required: ["usuario_id", "fecha", "modo", "resultado", "duracion_seg", "puntaje_total", "precision", "calificacion"],
    properties: {
        usuario_id: {bsonType: "objectId"},
        fecha: {bsonType: "date"},
        modo: {enum: ["historia", "libre"]},
        resultado: {enum: ["victoria", "derrota"]},
        duracion_seg: NUMERO_POSITIVO,
        puntaje_total: ENTERO_POSITIVO,
        precision: PORCENTAJE,
        calificacion: CALIFICACION
    },
    oneOf: [
        {
            //Historia
            properties: {modo: {enum: ["historia"]}, niveles: {bsonType: "array", minItems: 1, maxItems: 6, items: RESULTADO_NIVEL}},
            required: ["niveles"]
        },
        {
            //Libre
            properties: {
                modo: {enum: ["libre"]},
                mapa_id: {bsonType: "objectId"},
                perfectos: ENTERO_POSITIVO,
                buenos: ENTERO_POSITIVO,
                fallos: ENTERO_POSITIVO
            },
            required: ["mapa_id", "perfectos", "buenos", "fallos"]
        }
    ]
});


// 5.- INDICES
bd.usuarios.createIndex({usuario: 1}, {unique: true, name: "usuario_unico"});
bd.usuarios.createIndex({"estadisticas.puntaje_total": -1}, {name: "ranking_usuarios"});
bd.partidas.createIndex({usuario_id: 1, fecha: -1}, {name: "historial_usuario"});
bd.partidas.createIndex({"niveles.nivel_id": 1, "niveles.puntaje": -1}, {name: "ranking_por_nivel"});
bd.partidas.createIndex({duracion_seg: 1}, {name: "speedrun", partialFilterExpression: {resultado: "victoria", modo: "historia"}});
bd.partidas.createIndex({mapa_id: 1, puntaje_total: -1}, {name: "ranking_por_mapa", partialFilterExpression: {modo: "libre"}});
bd.mapas.createIndex({titulo: "text", artista: "text", etiquetas: "text"}, {name: "busqueda_texto", default_language: "spanish"});
bd.mapas.createIndex({titulo: 1, artista: 1, dificultad: 1}, {unique: true, name: "mapa_unico"});
bd.mapas.createIndex({estado: 1, fecha_subida: -1}, {name: "por_estado"});
bd.mapas.createIndex({creador_id: 1}, {name: "por_creador"});
bd.mapas.createIndex({descargas: -1}, {name: "populares"});
print("Indices listos");


// 6.- CATALOGO DE NIVELES
//NumberInt porque mongosh guarda los numeros como double
const NIVELES = [
    {_id: "tutorial", numero: NumberInt(0), nombre: "Tutorial: la entrada del castillo", enemigo: "Guardia novato", bpm: 96, num_notas: NumberInt(32), cancion: "tutorial.ogg", dificultad: "facil"},
    {_id: "nivel_1", numero: NumberInt(1), nombre: "Nivel 1: dentro del castillo", enemigo: "Guardia mayor", bpm: 138, num_notas: NumberInt(76), cancion: "nivel1.ogg", dificultad: "normal"},
    {_id: "nivel_2", numero: NumberInt(2), nombre: "Nivel 2: la torre del brujo", enemigo: "Brujo", bpm: 112, num_notas: NumberInt(74), cancion: "nivel2.ogg", dificultad: "dificil"}
];
NIVELES.forEach(n => bd.niveles.replaceOne({_id: n._id}, n, {upsert: true}));
print("Niveles: " + bd.niveles.countDocuments());


//Prueba: un documento mal hecho tiene que ser rechazado
try
{
    bd.usuarios.insertOne({usuario: "prueba", rol: "rey"});
    print("ERROR: la validacion no esta funcionando");
}
catch (e)
{
    print("Bien: MongoDB rechazo el documento invalido (codigo " + e.code + ")");
}

print("Base lista: " + bd.getCollectionNames().sort().join(", "));
