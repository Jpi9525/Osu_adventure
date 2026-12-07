//Paso 1: crear la base osu_adventure con sus colecciones, validaciones e indices
//Uso: mongosh "mongodb://localhost:27017/?replicaSet=rs0" scripts/01_crear_bd.js
//
//Se puede correr las veces que sea: si una coleccion ya existe, solo le actualiza la validacion
//(no borra datos). Los indices tampoco se duplican: createIndex no hace nada si ya existe.

const bd = db.getSiblingDB("osu_adventure"); //equivalente a "use osu_adventure" dentro de un script

//Crea la coleccion con su validador, o si ya existe le cambia el validador (collMod)
function crearOActualizar(nombre, esquema)
{
    const existe = bd.getCollectionNames().includes(nombre);
    if (existe)
    {
        bd.runCommand({collMod: nombre, validator: {$jsonSchema: esquema}, validationLevel: "strict", validationAction: "error"});
        print("Validacion actualizada: " + nombre);
    }
    else
    {
        //validationLevel strict: se valida todo insert y update
        //validationAction error: si no cumple, MongoDB rechaza la operacion (no solo avisa)
        bd.createCollection(nombre, {validator: {$jsonSchema: esquema}, validationLevel: "strict", validationAction: "error"});
        print("Coleccion creada: " + nombre);
    }
}

//Tipos que usamos mucho
const ENTERO_POSITIVO = {bsonType: ["int", "long"], minimum: 0};
const NUMERO_POSITIVO = {bsonType: "number", minimum: 0}; //"number" acepta int, long, double y decimal
const CALIFICACION = {enum: ["S", "A", "B", "C", "D"]};


//Coleccion: jugadores
//Un documento por jugador. Las estadisticas se guardan ya calculadas para que el perfil cargue rapido
crearOActualizar("jugadores", {
    bsonType: "object",
    required: ["usuario", "fecha_registro", "estadisticas"],
    properties: {
        usuario: {bsonType: "string", minLength: 3, maxLength: 20, pattern: "^[A-Za-z0-9_]+$",
                  description: "nombre del jugador: 3 a 20 letras, numeros o guion bajo"},
        fecha_registro: {bsonType: "date"},
        estadisticas: {
            bsonType: "object",
            required: ["partidas", "victorias", "derrotas", "mejor_puntaje", "tiempo_jugado_seg"],
            properties: {
                partidas: ENTERO_POSITIVO,
                victorias: ENTERO_POSITIVO,
                derrotas: ENTERO_POSITIVO,
                mejor_puntaje: ENTERO_POSITIVO,
                mejor_tiempo_seg: {bsonType: ["double", "int", "null"], description: "null hasta que gane una partida"},
                tiempo_jugado_seg: NUMERO_POSITIVO
            }
        }
    }
});


//Coleccion: niveles
//Catalogo de los niveles del modo historia. El _id es un texto ("tutorial") igual al que exporta el juego
crearOActualizar("niveles", {
    bsonType: "object",
    required: ["_id", "numero", "nombre", "enemigo", "bpm", "num_notas", "dificultad"],
    properties: {
        _id: {bsonType: "string"},
        numero: ENTERO_POSITIVO,
        nombre: {bsonType: "string"},
        enemigo: {bsonType: "string"},
        bpm: {bsonType: "number", minimum: 30, maximum: 300},
        num_notas: {bsonType: ["int", "long"], minimum: 1},
        cancion: {bsonType: "string"},
        dificultad: {enum: ["facil", "normal", "dificil"]}
    }
});


//Coleccion: canciones
//Biblioteca del modo free play. Cada cancion trae su partitura completa (el arreglo notas) y
//apunta a su audio, que vive en GridFS (bucket "audios"). Las notas pueden ser 30 o 600:
//por eso es un documento con un arreglo y no una tabla aparte
crearOActualizar("canciones", {
    bsonType: "object",
    required: ["titulo", "artista", "bpm", "desfase", "duracion_seg", "dificultad", "licencia",
               "notas", "num_notas", "audio_id", "subido_por", "fecha_subida", "descargas", "por_defecto"],
    properties: {
        titulo: {bsonType: "string", minLength: 1, maxLength: 80},
        artista: {bsonType: "string", minLength: 1, maxLength: 80},
        bpm: {bsonType: "number", minimum: 30, maximum: 300},
        desfase: {bsonType: "number"},
        duracion_seg: {bsonType: "number", minimum: 5, maximum: 600, description: "maximo 10 minutos"},
        dificultad: {enum: ["facil", "normal", "dificil"]},
        licencia: {enum: ["CC0", "CC-BY", "CC-BY-SA", "propia"], description: "solo canciones con licencia libre o propias"},
        notas: {
            bsonType: "array", minItems: 1,
            items: {
                bsonType: "object",
                required: ["t", "x", "y"],
                properties: {
                    t: {bsonType: "number", minimum: 0, description: "beat (o segundo si bpm = 60) en que hay que picarla"},
                    x: {bsonType: "number", minimum: 555, maximum: 1105}, //las mismas orillas que en el juego
                    y: {bsonType: "number", minimum: 175, maximum: 545}
                }
            }
        },
        num_notas: {bsonType: ["int", "long"], minimum: 1},
        audio_id: {bsonType: "objectId", description: "archivo en GridFS (audios.files)"},
        subido_por: {bsonType: "string", description: "usuario de MongoDB que la subio (rol creador o admin)"},
        fecha_subida: {bsonType: "date"},
        descargas: ENTERO_POSITIVO,
        por_defecto: {bsonType: "bool", description: "true = viene con el juego"},
        etiquetas: {bsonType: "array", items: {bsonType: "string"}}
    }
});


//Coleccion: partidas
//Hay DOS tipos de documento en la misma coleccion (oneOf):
// - modo historia: trae el arreglo "niveles" con el resultado de cada nivel jugado
// - modo libre: trae una sola cancion (cancion_id) con sus contadores
//En SQL esto serian dos tablas o muchas columnas vacias; aqui conviven con el campo "modo"
const RESULTADO_NIVEL = {
    bsonType: "object",
    required: ["nivel_id", "perfectos", "buenos", "fallos", "puntaje", "precision", "calificacion", "tiempo_seg", "completado"],
    properties: {
        nivel_id: {bsonType: "string"},
        perfectos: ENTERO_POSITIVO,
        buenos: ENTERO_POSITIVO,
        fallos: ENTERO_POSITIVO,
        puntaje: ENTERO_POSITIVO,
        precision: {bsonType: "number", minimum: 0, maximum: 100},
        calificacion: CALIFICACION,
        tiempo_seg: NUMERO_POSITIVO,
        completado: {bsonType: "bool"}
    }
};

crearOActualizar("partidas", {
    bsonType: "object",
    required: ["jugador_id", "fecha", "modo", "resultado", "duracion_seg", "puntaje_total", "precision"],
    properties: {
        jugador_id: {bsonType: "objectId"},
        fecha: {bsonType: "date"},
        modo: {enum: ["historia", "libre"]},
        resultado: {enum: ["victoria", "derrota"]},
        duracion_seg: NUMERO_POSITIVO,
        puntaje_total: ENTERO_POSITIVO,
        precision: {bsonType: "number", minimum: 0, maximum: 100}
    },
    oneOf: [
        {
            //Modo historia: niveles obligatorio (1 a 6) y sin cancion_id
            properties: {modo: {enum: ["historia"]}, niveles: {bsonType: "array", minItems: 1, maxItems: 6, items: RESULTADO_NIVEL}},
            required: ["niveles"]
        },
        {
            //Modo libre: una cancion con sus contadores y calificacion
            properties: {
                modo: {enum: ["libre"]},
                cancion_id: {bsonType: "objectId"},
                perfectos: ENTERO_POSITIVO,
                buenos: ENTERO_POSITIVO,
                fallos: ENTERO_POSITIVO,
                calificacion: CALIFICACION
            },
            required: ["cancion_id", "perfectos", "buenos", "fallos", "calificacion"]
        }
    ]
});


//Indices (uno por cada consulta importante)
print("\nCreando indices...");

bd.jugadores.createIndex({usuario: 1}, {unique: true, name: "usuario_unico"});

bd.partidas.createIndex({jugador_id: 1, fecha: -1}, {name: "historial_jugador"});
bd.partidas.createIndex({puntaje_total: -1}, {name: "ranking_global"});
bd.partidas.createIndex({"niveles.nivel_id": 1, "niveles.puntaje": -1}, {name: "ranking_por_nivel"}); //multikey: indexa cada nivel del arreglo
bd.partidas.createIndex({duracion_seg: 1}, {name: "speedrun", partialFilterExpression: {resultado: "victoria", modo: "historia"}}); //parcial: solo victorias de historia
bd.partidas.createIndex({cancion_id: 1, puntaje_total: -1}, {name: "ranking_por_cancion", partialFilterExpression: {modo: "libre"}});
bd.partidas.createIndex({fecha: -1}, {name: "por_fecha"});

bd.canciones.createIndex({titulo: "text", artista: "text", etiquetas: "text"}, {name: "busqueda_texto", default_language: "spanish"});
bd.canciones.createIndex({titulo: 1, artista: 1, dificultad: 1}, {unique: true, name: "cancion_unica"});
bd.canciones.createIndex({descargas: -1}, {name: "populares"});

print("Indices listos");


//Catalogo de niveles del modo historia.
//replaceOne con upsert: si el nivel ya existe lo reemplaza, si no lo crea (asi el script se puede repetir).
//NumberInt: en mongosh los numeros son double por defecto, y el validador pide enteros
print("\nCargando catalogo de niveles...");

const NIVELES = [
    {_id: "tutorial", numero: NumberInt(0), nombre: "Tutorial: la entrada del castillo", enemigo: "Guardia novato", bpm: 96, num_notas: NumberInt(32), cancion: "tutorial.ogg", dificultad: "facil"},
    {_id: "nivel_1", numero: NumberInt(1), nombre: "Nivel 1: dentro del castillo", enemigo: "Guardia mayor", bpm: 138, num_notas: NumberInt(76), cancion: "nivel1.ogg", dificultad: "normal"},
    {_id: "nivel_2", numero: NumberInt(2), nombre: "Nivel 2: la torre del brujo", enemigo: "Brujo", bpm: 112, num_notas: NumberInt(74), cancion: "nivel2.ogg", dificultad: "dificil"}
];
//Los mismos datos que las partituras del juego (assets/partituras en la rama graficacion)
NIVELES.forEach(n => bd.niveles.replaceOne({_id: n._id}, n, {upsert: true}));
print("Niveles en el catalogo: " + bd.niveles.countDocuments());


//Prueba de la validacion: este documento esta mal a proposito (resultado "empate" no existe
//y le faltan campos), asi que MongoDB debe rechazarlo
print("\nProbando la validacion con un documento invalido...");
try
{
    bd.partidas.insertOne({jugador_id: new ObjectId(), fecha: new Date(), modo: "historia", resultado: "empate"});
    print("ERROR: el documento invalido se inserto (la validacion no esta funcionando)");
}
catch (e)
{
    print("Bien: MongoDB rechazo el documento (codigo " + e.code + " = no cumple el $jsonSchema)");
}

print("\nBase osu_adventure lista. Colecciones: " + bd.getCollectionNames().sort().join(", "));
