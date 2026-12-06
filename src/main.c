//Librerias
#include "raylib.h"
#include <math.h>
#include <stddef.h> //para usar NULL (puntero que no apunta a nada)
#include "pila_estados.h" //Nuestra pila de estados (menu, exploracion, pausa...)
#include "rostro.h" //El rostro como grafo (la mascara del heroe y la cara del brujo)

//Constantes de la ventana
#define ANCHO_VENTANA 1280
#define ALTO_VENTANA 720

//Constantes del juego
#define TAM_MAPA 20.0f
#define NUM_PAREDES 4

//La vida del heroe se guarda en MEDIOS con un entero: 5 vidas = 10 medios
//Asi "quitar media vida" es restar 1 y nunca hay errores de decimales
#define VIDA_MAX_MEDIOS 10

//Constantes del combate de ritmo
#define TIEMPO_APARICION 1.0f //la nota aparece 1 segundo antes de su golpe (lo que tarda el anillo en cerrarse)
#define RADIO_NOTA 45.0f //radio del circulo que hay que picar

//Ventanas de tiempo para calificar un clic: que tan lejos del golpe exacto fue, antes o despues
#define VENTANA_PERFECTO 0.08f //a menos de 0.08 s del golpe: perfecto, no quita vida
#define VENTANA_BIEN 0.18f //a menos de 0.18 s: bien, quita medio corazon. Mas lejos es fallo y quita uno completo
#define DURACION_JUICIO 0.6f

//Constantes de los ataques
#define MAX_ATAQUES 16 //cuantos ataques del enemigo pueden estar volando al mismo tiempo

//El espadazo del heroe: sube (embestida), corta en arco y regresa
#define TAJO_SUBIDA 0.12f //segundos que tarda en subir
#define TAJO_CORTE 0.12f //segundos que dura el arco de la espada
#define TAJO_REGRESO 0.16f //segundos que tarda en bajar
#define TAJO_ALTURA 120.0f //cuantos pixeles sube el retrato del heroe
#define LARGO_ESPADA 130.0f
#define ANGULO_TAJO 60.0f //la espada gira de -60 a +60 grados (0 = apuntando hacia arriba)
#define DURACION_SACUDIDA 0.25f //cuanto tiempo tiembla un retrato al recibir un golpe //cuanto tiempo se ve el texto "PERFECTO", "BIEN" o "FALLO"


//Estructuras
typedef struct Heroe
{
    Vector3 pos; //posicion del centro del heroe
    float tam; //lado del cubo
    float velocidad; //unidades por segundo
    int vida_medios; //vida en medios (10 = 5 corazones llenos)
} Heroe;

typedef struct Pared
{
    Vector3 centro; //centro de la caja
    Vector3 tam; //ancho (x), alto (y), largo (z)
    Color color;
} Pared;

//Una nota de la partitura: en que beat cae y donde aparece en la pantalla.
//Se guarda en beats y no en segundos para que la partitura no dependa de la velocidad de la cancion
typedef struct NotaPartitura
{
    float beat; //en que beat de la cancion hay que picarla 
    Vector2 pos; //centro del circulo (dentro del area de ritmo)
} NotaPartitura;

//La partitura completa de un nivel 
typedef struct Partitura
{
    const NotaPartitura *notas; //el arreglo con todas las notas, ordenadas por beat
    int num_notas; //cuantas notas tiene el arreglo
    float bpm; //beats por minuto de la cancion
    float desfase; //segundo de la cancion en el que cae el beat 0 (casi todas las canciones tardan un poco en empezar)
    const char *archivo_musica; //ruta de la cancion (desde la carpeta del proyecto)
} Partitura;

//Cada enemigo ataca distinto (se guarda en el enemigo y lo usa el combate)
typedef enum TipoAtaque
{
    ATAQUE_LANZA, //Guardia novato: una lanza lenta que se ve venir
    ATAQUE_BALLESTA, //Guardia: dos flechas rapidas, una tras otra
    ATAQUE_ORBE //Brujo: un orbe que zigzaguea, despues de cargarlo un momento
} TipoAtaque;

//Un ataque del enemigo que baja hacia el heroe. Cuando choca con su cara le quita vida
typedef struct Ataque
{
    TipoAtaque tipo;
    Vector2 inicio; //desde donde salio
    Vector2 pos; //donde va ahorita
    float velocidad; //pixeles por segundo
    float t; //segundos que lleva volando
    float espera; //segundos antes de salir (la segunda flecha y la carga del orbe esperan)
    int dano_medios; //cuanta vida le quita al heroe al chocar
    int activo; //1 = esta en uso, 0 = esta casilla del arreglo esta libre
} Ataque;

//Un enemigo en el mapa. Cuando el heroe lo toca empieza el combate
typedef struct Enemigo
{
    const char *nombre; //lo que se muestra en el combate
    Vector3 pos; //posicion del centro en el mapa
    float tam; //lado del cubo (por ahora los enemigos tambien son cubos)
    Color color;
    int vivo; //1 = sigue en el mapa, 0 = ya lo vencimos y desaparece
    const Partitura *partitura; //las notas que salen al pelear contra el (cada nivel tiene la suya)
    TipoAtaque tipo_ataque; //como ataca cuando fallas
    int es_tutorial; //1 = antes de pelear se muestra el tutorial
} Enemigo;

//Una pantalla del tutorial: un titulo y dos renglones de explicacion.
//La animacion de cada pantalla se dibuja aparte (ver dibujar_demo_tutorial)
typedef struct PantallaTutorial
{
    const char *titulo;
    const char *linea1;
    const char *linea2;
} PantallaTutorial;


//Partituras de los niveles
//El area de ritmo va de x = 420 a 1240 y de y = 40 a 680. Como el anillo mide hasta 3 radios (135 px),
//las notas van entre x = 555..1105 y y = 175..545 para que nunca se salgan

//Tutorial: cancion de 100 BPM que dura 72 beats (43.2 segundos).
//Los primeros 8 beats son de preparacion y luego hay una nota cada 2 beats (1.2 segundos), muy facil.
//En la cancion suena una campanita justo en cada beat donde hay nota
static const NotaPartitura NOTAS_TUTORIAL[] =
{
    //Primero en el centro y a los lados, para aprender
    {8.0f, {830, 360}}, {10.0f, {680, 360}}, {12.0f, {830, 360}}, {14.0f, {980, 360}},
    //Luego dan dos vueltas lentas en circulo
    {16.0f, {830, 210}}, {18.0f, {945, 230}}, {20.0f, {1029, 285}}, {22.0f, {1060, 360}},
    {24.0f, {1029, 435}}, {26.0f, {945, 490}}, {28.0f, {830, 510}}, {30.0f, {715, 490}},
    {32.0f, {631, 435}}, {34.0f, {600, 360}}, {36.0f, {631, 285}}, {38.0f, {715, 230}},
    {40.0f, {830, 210}}, {42.0f, {945, 230}}, {44.0f, {1029, 285}}, {46.0f, {1060, 360}},
    {48.0f, {1029, 435}}, {50.0f, {945, 490}}, {52.0f, {830, 510}}, {54.0f, {715, 490}},
    {56.0f, {631, 435}}, {58.0f, {600, 360}}, {60.0f, {631, 285}}, {62.0f, {715, 230}}
};

//sizeof(arreglo) / sizeof(un elemento) = cuantos elementos tiene (asi no hay que contarlos a mano)
static const Partitura PARTITURA_TUTORIAL =
{
    NOTAS_TUTORIAL,
    sizeof(NOTAS_TUTORIAL) / sizeof(NOTAS_TUTORIAL[0]),
    100.0f, //BPM de la cancion
    0.0f, //en esta cancion el beat 0 cae justo en el segundo 0
    "assets/musica/tutorial.ogg"
};


//Variables globales del juego
//Antes estaban dentro del main, pero ahora varias funciones (actualizar y dibujar) las necesitan,
//por eso van aqui arriba. El "static" hace que solo este archivo las pueda ver

//La pila que guarda en que estado esta el juego
static PilaEstados pila;

//La camara y el heroe
static Camera3D camara;
static Heroe heroe;

//Paredes del escenario de prueba
static Pared paredes[NUM_PAREDES] = 
{
    {{-4.0f, 1.0f, -3.0f}, {6.0f, 2.0f, 1.0f}, GRAY},
    {{5.0f, 1.0f,  2.0f}, {1.0f, 2.0f, 6.0f}, GRAY},
    {{3.0f, 1.0f, -6.0f}, {1.0f, 2.0f, 4.0f}, GRAY},
    {{-2.0f, 0.5f,  4.0f}, {2.0f, 1.0f, 2.0f}, BROWN}, //una caja
};

//La direcciones de la camara sobre el piso. Como la camara esta en diagonal,
//"arriba en la pantalla" es el vector (-1, 0, -1) del mundo (normalizado)
static const Vector3 ADELANTE = {-0.7071f, 0.0f, -0.7071f};
static const Vector3 DERECHA  = {0.7071f, 0.0f, -0.7071f};

//La distancia fija de la camara al heroe (para seguirlo)
static const Vector3 DISTANCIA_CAMARA = {10.0f, 10.0f, 10.0f};

//Enemigo de prueba 
static Enemigo enemigo_prueba;

//Variables del combate
static Enemigo *enemigo_actual = NULL; //apunta al enemigo contra el que estamos peleando

//La cancion del combate. Music es un "stream" (raylib no carga toda la cancion a memoria,
//la va leyendo del archivo poco a poco mientras suena)
static Music musica_combate;
static int musica_cargada = 0; //1 si la cancion se pudo abrir
static int musica_pausada = 0; //1 si la pausamos con P (para reanudarla al volver)

//Variables del combate de ritmo
static float tiempo_combate = 0.0f; //segundos que lleva el combate (en la pausa no avanza)
static int nota_actual = 0; //la proxima nota que toca picar 

//Cuantas notas van de cada tipo (tambien nos van a servir para exportar la partida a la base de datos)
static int perfectos = 0;
static int buenos = 0;
static int fallos = 0;

//El ultimo juicio, para dibujar el texto encima de la nota que se califico
static const char *juicio_texto = NULL; //"PERFECTO", "BIEN" o "FALLO" (NULL = no hay nada que mostrar)
static Color juicio_color;
static Vector2 juicio_pos;
static float juicio_inicio = 0.0f; //en que segundo del combate se califico

//Pantallas del tutorial, en el orden en que se muestran (la fuente de raylib no tiene acentos)
#define NUM_PANTALLAS_TUTORIAL 5
static const PantallaTutorial PANTALLAS_TUTORIAL[NUM_PANTALLAS_TUTORIAL] =
{
    {"Cada enemigo te reta a una cancion", "Si sobrevives hasta que termine, el enemigo cae", "La barra rosa te dice cuanto falta"},
    {"Pica los circulos", "Cuando el anillo toque el circulo, da clic encima", "Tambien puedes apuntar con el mouse y picar con Z o X"},
    {"Entre mas exacto, mejor", "Perfecto no te quita vida, bien te quita medio corazon", "y si fallas o lo dejas pasar pierdes un corazon completo"},
    {"Cuida tus corazones", "Tienes 5 corazones para toda la cancion", "Si se acaban antes de que termine, pierdes"},
    {"Listo?", "La cancion del tutorial es lenta y suena una campanita", "justo cuando hay que picar. Suerte!"}
};

//Variables del tutorial
static int pantalla_tutorial = 0; //en que pantalla vamos (0 a 4)
static float tiempo_tutorial = 0.0f; //segundos en la pantalla actual (para las animaciones)
static Enemigo *enemigo_tutorial = NULL; //contra quien peleamos al terminar el tutorial
static int tutorial_visto = 0; //1 = ya se mostro en esta partida y no se repite

//Variables de la pantalla de resultado (victoria o derrota)
static int resultado_gano = 0; //1 = victoria, 0 = derrota
static int resultado_con_puntos = 0; //1 = venimos de un combate y hay puntos que mostrar
static const char *resultado_enemigo = NULL; //nombre del enemigo del combate
static float tiempo_resultado = 0.0f; //segundos desde que aparecio la pantalla (para las animaciones)

//Los marcos de los retratos y el centro y radio de cada cara (los usan los ataques para chocar)
static const Rectangle MARCO_ENEMIGO = {40, 40, 320, 300};
static const Rectangle MARCO_HEROE = {90, 430, 220, 190};
static const Vector2 CARA_ENEMIGO = {200, 180}; //centro del marco, 10 px mas arriba (igual que en dibujar_retrato)
static const float RADIO_CARA_ENEMIGO = 96.0f; //0.32 * alto del marco
static const Vector2 CARA_HEROE = {200, 515};
static const float RADIO_CARA_HEROE = 60.0f;

//Los ataques del enemigo que estan volando. Es un arreglo fijo: cada ataque nuevo usa una casilla
//libre y al chocar la libera (asi no hacemos malloc y free varias veces por segundo)
static Ataque ataques[MAX_ATAQUES];

//El espadazo del heroe (solo puede haber uno a la vez, asi que basta con su tiempo)
static float tiempo_tajo = -1.0f; //segundos desde que empezo; negativo = no hay tajo
static int tajo_pego = 0; //1 = la espada ya toco al enemigo en este tajo (para no pegar dos veces)
static float marca_corte = 0.0f; //segundos que le quedan a la marca del corte sobre la cara del enemigo

//La mascara del heroe: es la cara del villano (el grafo de rostro.c) y reacciona en el combate
static Rostro mascara_heroe;
static float tiempo_expresion = 0.0f; //segundos que le quedan a la expresion antes de volver a seria

static float sacudida_enemigo = 0.0f; //segundos que le quedan temblando al retrato del enemigo
static float sacudida_heroe = 0.0f;

//El area donde aparecen los circulos (la usan actualizar y dibujar, por eso es global)
static const Rectangle AREA_RITMO = {420, 40, 820, 640};

//Variables del menu principal
#define NUM_OPCIONES 3
static const char *OPCIONES_MENU[NUM_OPCIONES] = {"Iniciar historia", "Jugar", "Salir"}; //el texto de cada boton
static int opcion_menu = 0; //la opcion que esta seleccionada ahorita (0, 1 o 2)
static int salir = 0; //se pone en 1 cuando eligen "Salir" y eso termina el ciclo principal


//Colisiones del heroe con las paredes

//Caja de colision alineada a los ejes (AABB): esquina minima y maxima
BoundingBox caja_de(Vector3 centro, Vector3 tam)
{
    BoundingBox caja;
    caja.min = (Vector3){centro.x - tam.x/2, centro.y - tam.y/2, centro.z - tam.z/2};
    caja.max = (Vector3){centro.x + tam.x/2, centro.y + tam.y/2, centro.z + tam.z/2};
    return caja;
}

//Devuelve 1 si el heroe, puesto en 'pos', choca con alguna pared
//(ya no recibe las paredes como parametro porque ahora son globales)
int choca_con_paredes(Vector3 pos, float tam)
{
    BoundingBox caja_heroe = caja_de(pos, (Vector3){tam, tam, tam});

    for (int i = 0; i < NUM_PAREDES; i++)
    {
        BoundingBox caja_pared = caja_de(paredes[i].centro, paredes[i].tam);
        if (CheckCollisionBoxes(caja_heroe, caja_pared))
        {
            return 1;
        }
    }
    return 0;
}


//Empezar y terminar un combate

//Si habia una cancion cargada la detiene y libera su memoria
void detener_musica(void)
{
    if (musica_cargada)
    {
        StopMusicStream(musica_combate);
        UnloadMusicStream(musica_combate); //cerramos el archivo (como un free)
        musica_cargada = 0;
    }
}

//Carga la cancion y la pone desde el inicio
void empezar_musica(const char *archivo)
{
    detener_musica(); //por si quedo otra cargada (por ejemplo si saliste al menu desde la pausa)

    musica_combate = LoadMusicStream(archivo);
    //Si no encontro el archivo (o la compu no tiene bocinas) esto da falso
    musica_cargada = IsAudioDeviceReady() && IsMusicValid(musica_combate);
    musica_pausada = 0;

    if (musica_cargada)
    {
        musica_combate.looping = false; //que suene una sola vez: cuando termina, termina el combate
        PlayMusicStream(musica_combate);
    }
}

//Se llama cuando el heroe toca al enemigo del tutorial: primero se explica y luego se pelea
void iniciar_tutorial(Enemigo *enemigo)
{
    enemigo_tutorial = enemigo; //lo guardamos para empezar el combate contra el al terminar
    pantalla_tutorial = 0;
    tiempo_tutorial = 0.0f;
    pila_push(&pila, ESTADO_TUTORIAL);
}

//Se llama cuando el heroe toca a un enemigo: guarda contra quien peleamos y mete el COMBATE en la pila
void iniciar_combate(Enemigo *enemigo)
{
    enemigo_actual = enemigo; //guardamos la direccion del enemigo para poder "matarlo" al ganar

    //El ritmo empieza desde cero: reloj en 0, la primera nota de la partitura y la cancion desde el inicio
    tiempo_combate = 0.0f;
    nota_actual = 0;
    perfectos = 0;
    buenos = 0;
    fallos = 0;
    juicio_texto = NULL;

    //Ningun ataque volando y nadie temblando
    for (int i = 0; i < MAX_ATAQUES; i++) ataques[i].activo = 0;

    //La mascara empieza seria, y la dibujamos una vez para que el primer cuadro no salga vacio
    rostro_poner_expresion(&mascara_heroe, EXPRESION_SERIA);
    tiempo_expresion = 0.0f;
    rostro_dibujar_en_lienzo(&mascara_heroe, 0.0f);
    tiempo_tajo = -1.0f;
    marca_corte = 0.0f;
    sacudida_enemigo = 0.0f;
    sacudida_heroe = 0.0f;
    empezar_musica(enemigo->partitura->archivo_musica);

    pila_push(&pila, ESTADO_COMBATE);
}

//Mete la pantalla de resultado encima de lo que haya en la pila.
//Al cerrarla se hace pop y aparece lo de abajo: el mapa si ganamos, el menu si perdimos
void mostrar_resultado(int gano, int con_puntos)
{
    resultado_gano = gano;
    resultado_con_puntos = con_puntos;
    tiempo_resultado = 0.0f;
    pila_push(&pila, ESTADO_RESULTADO);
}

//Ganamos (la cancion termino y seguimos vivos): el enemigo desaparece del mapa,
//quitamos el COMBATE y encima de la exploracion mostramos la VICTORIA
void ganar_combate(void)
{
    detener_musica();
    enemigo_actual->vivo = 0; //como es un puntero, esto cambia al enemigo original del mapa
    resultado_enemigo = enemigo_actual->nombre; //lo guardamos antes de soltar el puntero
    enemigo_actual = NULL;
    pila_pop(&pila); //sale COMBATE
    mostrar_resultado(1, 1); //entra RESULTADO encima de EXPLORACION
}

//Perdimos: vaciamos la pila, dejamos el MENU y encima la DERROTA
void perder_combate(void)
{
    detener_musica();
    resultado_enemigo = enemigo_actual->nombre;
    enemigo_actual = NULL;
    pila_vaciar(&pila);
    pila_push(&pila, ESTADO_MENU);
    mostrar_resultado(0, 1); //entra RESULTADO encima del MENU
}


//Estado: EXPLORACION

//Pone al heroe y a la camara en su posicion inicial
//(la usaremos cada vez que se empiece una partida nueva)
void reiniciar_mundo(void)
{
    //El heroe (que por ahora es un cubo rojo) empieza en el centro del mapa, con un tamaño de 1 y velocidad de 5 unidades por segundo.
    heroe.pos = (Vector3){ 0.0f, 0.5f, 0.0f };
    heroe.tam = 1.0f;
    heroe.velocidad = 5.0f;
    heroe.vida_medios = VIDA_MAX_MEDIOS; //empieza con los 5 corazones llenos

    //El primer enemigo es el del tutorial: su cancion es lenta y facil
    enemigo_prueba.nombre = "Guardia novato";
    enemigo_prueba.pos = (Vector3){-6.0f, 0.6f, 6.0f};
    enemigo_prueba.tam = 1.2f;
    enemigo_prueba.color = (Color){60, 70, 140, 255};
    enemigo_prueba.vivo = 1;
    enemigo_prueba.partitura = &PARTITURA_TUTORIAL;
    enemigo_prueba.es_tutorial = 1;
    enemigo_prueba.tipo_ataque = ATAQUE_LANZA; //el del tutorial ataca lento
    tutorial_visto = 0; //en cada partida nueva se vuelve a mostrar (se puede saltar con S)

    //Camara isometrica: en diagonal, arriba del heroe, con proyeccion ortografica
    camara.position = DISTANCIA_CAMARA; //la posición de la camara en el mundo
    camara.target = (Vector3){ 0.0f, 0.0f, 0.0f }; //a donde mira
    camara.up = (Vector3){ 0.0f, 1.0f, 0.0f }; //que direccion es "arriba"
    camara.fovy = 14.0f; //en ortografica: cuantas unidades del mundo se ven de alto
    camara.projection = CAMERA_ORTHOGRAPHIC; //la proyeccion ortografica (sin perspectiva)
}

//Todo lo que se mueve en la exploracion (antes estaba en la parte "1.ACTUALIZAR" del ciclo)
void actualizar_exploracion(float dt)
{
    //TEMPORAL para probar el HUD: K quita media vida y L cura media vida.
    //Despues el dano lo haran los combates y las trampas, y estas teclas se quitan.
    if (IsKeyPressed(KEY_K))
    {
        heroe.vida_medios--;
    }
    if (IsKeyPressed(KEY_L) && heroe.vida_medios < VIDA_MAX_MEDIOS) //no puede pasar del maximo
    {
        heroe.vida_medios++;
    }

    //Si se queda sin vida: vaciamos la pila, dejamos el MENU y encima la DERROTA (sin puntos, no fue combate)
    if (heroe.vida_medios <= 0)
    {
        pila_vaciar(&pila);
        pila_push(&pila, ESTADO_MENU);
        mostrar_resultado(0, 0);
        return;
    }

    //P: pausar. Metemos PAUSA encima de EXPLORACION en la pila.
    //El return hace que ya no se mueva nada en este cuadro.
    if (IsKeyPressed(KEY_P))
    {
        pila_push(&pila, ESTADO_PAUSA);
        return;
    }

    //Esta parte es para leer el teclado y mover al heroe
    float en_x = 0.0f; //-1 izquierda,+1 derecha
    float en_y = 0.0f; //-1 abajo,+1 arriba
    if (IsKeyDown(KEY_D)) en_x += 1.0f;
    if (IsKeyDown(KEY_A)) en_x -= 1.0f;
    if (IsKeyDown(KEY_W)) en_y += 1.0f;
    if (IsKeyDown(KEY_S)) en_y -= 1.0f;

    //Esto convierte la direccion de la pantalla a direccion del mundo ya que la camara esta en diagonal
    float mov_x = DERECHA.x * en_x + ADELANTE.x * en_y;
    float mov_z = DERECHA.z * en_x + ADELANTE.z * en_y;

    //Normalizamos para que la velocidad sea la misma en diagonal y en horizontal/vertical
    float largo = sqrtf(mov_x * mov_x + mov_z * mov_z);
    if (largo > 0.0f)
    {
        mov_x /= largo;
        mov_z /= largo;
    }

    //Movemos un eje a la vez para que, si choca en un eje, todavia pueda deslizarse por la pared en el otro
    Vector3 nueva = heroe.pos;

    nueva.x += mov_x * heroe.velocidad * dt;
    if (choca_con_paredes(nueva, heroe.tam))
    {
        nueva.x = heroe.pos.x; //si choca en x, entonces regresa a donde estaba en X
    }

    nueva.z += mov_z * heroe.velocidad * dt;
    if (choca_con_paredes(nueva, heroe.tam))
    {
        nueva.z = heroe.pos.z; //si choca ahora en z, entonces regresa a donde estaba en Z
    }

    heroe.pos = nueva;

    //Ahora limitamos al heroe a que no se salga del mapa
    float limite = TAM_MAPA / 2 - heroe.tam / 2;
    if (heroe.pos.x >  limite) heroe.pos.x =  limite;
    if (heroe.pos.x < -limite) heroe.pos.x = -limite;
    if (heroe.pos.z >  limite) heroe.pos.z =  limite;
    if (heroe.pos.z < -limite) heroe.pos.z = -limite;

    //Si el heroe toca al enemigo (y sigue vivo), empieza el combate.
    //Es la misma colision AABB de las paredes, pero en vez de detener al heroe, cambia de estado.
    if (enemigo_prueba.vivo)
    {
        BoundingBox caja_heroe = caja_de(heroe.pos, (Vector3){heroe.tam, heroe.tam, heroe.tam});
        BoundingBox caja_enemigo = caja_de(enemigo_prueba.pos, (Vector3){enemigo_prueba.tam, enemigo_prueba.tam, enemigo_prueba.tam});
        if (CheckCollisionBoxes(caja_heroe, caja_enemigo))
        {
            //Si es el enemigo del tutorial y todavia no lo vemos, primero va el tutorial
            if (enemigo_prueba.es_tutorial && !tutorial_visto)
            {
                iniciar_tutorial(&enemigo_prueba);
            }
            else
            {
                iniciar_combate(&enemigo_prueba); //el & manda la direccion del enemigo, no una copia
            }
            return;
        }
    }

    //Suavizamos el movimiento de la camara para que siga al heroe, pero con un poco de retraso.
    float t = 5.0f * dt;
    if (t > 1.0f) t = 1.0f;
    camara.target.x += (heroe.pos.x - camara.target.x) * t;
    camara.target.z += (heroe.pos.z - camara.target.z) * t;
    camara.position.x = camara.target.x + DISTANCIA_CAMARA.x;
    camara.position.y = camara.target.y + DISTANCIA_CAMARA.y;
    camara.position.z = camara.target.z + DISTANCIA_CAMARA.z;
}

//Todo lo que se dibuja en la exploracion (antes estaba en la parte "DIBUJAR" del ciclo)
//HUD (los indicadores que se dibujan encima del juego)

//Dibuja un corazon con dos circulos (la parte de arriba) y un triangulo (la punta).
//(x, y) es la esquina superior izquierda del corazon y 'tam' es su ancho.
void dibujar_corazon(float x, float y, float tam, Color color)
{
    float r = tam / 4.0f; //radio de cada circulo (los 2 circulos juntos miden todo el ancho)

    DrawCircle((int)(x + r), (int)(y + r), r, color); //circulo izquierdo
    DrawCircle((int)(x + 3 * r), (int)(y + r), r, color); //circulo derecho

    //La punta: los vertices van en sentido antihorario porque raylib lo pide asi
    //(izquierda, punta de abajo, derecha)
    DrawTriangle((Vector2){x, y + r * 1.3f}, (Vector2){x + tam / 2, y + tam}, (Vector2){x + tam, y + r * 1.3f}, color);
}

//(x0, y0) es donde empieza el primer corazon. Lo recibimos como parametro porque
//en la exploracion van arriba a la izquierda y en el combate van debajo de la cara del heroe
//Dibuja UN corazon de la vida: 2 medios o mas = lleno, 1 = medio, 0 o menos = vacio.
//Antes esto estaba dentro del for de dibujar_hud, pero el tutorial necesita dibujar corazones sueltos
void dibujar_corazon_vida(float x, float y, float tam, int medios_de_este)
{
    const Color ROJO = {220, 40, 50, 255};
    const Color VACIO = {70, 70, 80, 255};

    dibujar_corazon(x, y, tam, VACIO); //primero siempre el corazon vacio (gris)

    if (medios_de_este >= 2)
    {
        dibujar_corazon(x, y, tam, ROJO); //corazon lleno encima del gris
    }
    else if (medios_de_este == 1)
    {
        //Medio corazon: BeginScissorMode solo deja dibujar dentro de un rectangulo,
        //asi que dibujamos el corazon rojo completo pero solo se ve su mitad izquierda
        BeginScissorMode((int)x, (int)y, (int)(tam / 2), (int)tam);
            dibujar_corazon(x, y, tam, ROJO);
        EndScissorMode();
    }
}

//Dibuja los 5 corazones con 'medios' de vida. Recibe los medios (y no usa heroe.vida_medios)
//porque el tutorial tambien dibuja corazones con una vida de ejemplo
void dibujar_vidas(float x0, float y0, int medios)
{
    const float tam = 36.0f; //ancho de cada corazon

    //Un corazon por cada 2 medios (10 medios = 5 corazones)
    for (int i = 0; i < VIDA_MAX_MEDIOS / 2; i++)
    {
        float x = x0 + i * (tam + 8); //cada corazon 8 pixeles despues del anterior
        dibujar_corazon_vida(x, y0, tam, medios - i * 2); //los medios que le tocan a este corazon
    }
}

//El HUD dibuja los corazones con la vida real del heroe
void dibujar_hud(float x0, float y0)
{
    dibujar_vidas(x0, y0, heroe.vida_medios);
}

void dibujar_exploracion(void)
{
    //Todo lo 3D va entre BeginMode3D y EndMode3D.
    //BeginMode3D activa la proyeccion de la camara y el z-buffer
    BeginMode3D(camara);

        //Dibujamos el piso (un poco abajo de 0 para que no se pelee con la rejilla)
        DrawPlane((Vector3){0.0f, -0.01f, 0.0f}, (Vector2){ TAM_MAPA, TAM_MAPA }, (Color){70, 110, 60, 255});
        DrawGrid((int)TAM_MAPA, 1.0f);

        //Ahora las paredes
        for (int i = 0; i < NUM_PAREDES; i++)
        {
            DrawCube(paredes[i].centro, paredes[i].tam.x, paredes[i].tam.y, paredes[i].tam.z, paredes[i].color);
            DrawCubeWires(paredes[i].centro, paredes[i].tam.x, paredes[i].tam.y, paredes[i].tam.z, DARKGRAY);
        }

        //Dibujamos al heroe (por ahora un cubo rojo)
        DrawCube(heroe.pos, heroe.tam, heroe.tam, heroe.tam, (Color){ 200, 60, 60, 255 });
        DrawCubeWires(heroe.pos, heroe.tam, heroe.tam, heroe.tam, MAROON);

        //Dibujamos al enemigo solo si sigue vivo (al vencerlo desaparece)
        if (enemigo_prueba.vivo)
        {
            float t = enemigo_prueba.tam;
            DrawCube(enemigo_prueba.pos, t, t, t, enemigo_prueba.color);
            DrawCubeWires(enemigo_prueba.pos, t, t, t, DARKBLUE);
        }

    EndMode3D();

    // Texto 2D encima de la escena
    DrawText("WASD: moverse   P: pausa", 10, 10, 20, RAYWHITE);
    dibujar_hud(20.0f, 45.0f); //los corazones van al final para que queden encima de todo
}


//Estado: COMBATE
//Los circulos salen siguiendo la partitura y hay que picarlos cuando el anillo toca el circulo.
//Perfecto no quita vida, bien quita medio corazon y fallo quita uno completo.
//El enemigo no tiene vida: se gana sobreviviendo hasta que se acaba la cancion

//Cuantas notas tiene la partitura del enemigo actual
int total_notas(void)
{
    return enemigo_actual->partitura->num_notas;
}

//La nota n de la partitura
const NotaPartitura *nota_de(int n)
{
    return &enemigo_actual->partitura->notas[n];
}

//En que segundo de la cancion hay que picar la nota n
float tiempo_de_nota(int n)
{
    const Partitura *p = enemigo_actual->partitura;
    return p->desfase + nota_de(n)->beat * (60.0f / p->bpm); //beats a segundos: cada beat dura 60 / BPM
}

//Cambia la expresion de la mascara por un rato; al acabarse el tiempo regresa a seria
void cambiar_expresion_heroe(Expresion e, float duracion)
{
    rostro_poner_expresion(&mascara_heroe, e);
    tiempo_expresion = duracion;
}

//Cuanto se ha movido el retrato del heroe por la embestida (0 = en su lugar, -TAJO_ALTURA = arriba)
float desplazamiento_heroe(void)
{
    if (tiempo_tajo < 0.0f) return 0.0f;

    if (tiempo_tajo < TAJO_SUBIDA) //subiendo
    {
        return -TAJO_ALTURA * (tiempo_tajo / TAJO_SUBIDA);
    }
    if (tiempo_tajo < TAJO_SUBIDA + TAJO_CORTE) //arriba, cortando
    {
        return -TAJO_ALTURA;
    }
    float t = (tiempo_tajo - TAJO_SUBIDA - TAJO_CORTE) / TAJO_REGRESO; //bajando: de 0 a 1
    if (t > 1.0f) t = 1.0f;
    return -TAJO_ALTURA * (1.0f - t);
}

//El centro de la cara del heroe ahora mismo (sube con la embestida)
Vector2 cara_heroe_actual(void)
{
    return (Vector2){CARA_HEROE.x, CARA_HEROE.y + desplazamiento_heroe()};
}

//Angulo de la espada en grados: gira de -60 a +60 mientras dura el corte
float angulo_espada(void)
{
    float t = (tiempo_tajo - TAJO_SUBIDA) / TAJO_CORTE; //de 0 a 1 durante el corte
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return -ANGULO_TAJO + 2.0f * ANGULO_TAJO * t;
}

//La espada sale de arriba de la cabeza del heroe (su "mano")
Vector2 mano_heroe(void)
{
    Vector2 cara = cara_heroe_actual();
    return (Vector2){cara.x, cara.y - RADIO_CARA_HEROE};
}

//La punta de la espada: desde la mano, LARGO_ESPADA pixeles en la direccion del angulo.
//Con angulo 0 apunta hacia arriba, por eso x usa seno y y usa -coseno
Vector2 punta_espada(void)
{
    Vector2 mano = mano_heroe();
    float a = angulo_espada() * DEG2RAD; //raylib trae DEG2RAD = PI / 180
    return (Vector2){mano.x + sinf(a) * LARGO_ESPADA, mano.y - cosf(a) * LARGO_ESPADA};
}

//Empieza un espadazo (si ya habia uno, vuelve a empezar)
void iniciar_tajo(void)
{
    tiempo_tajo = 0.0f;
    tajo_pego = 0;
}

//Lanza el ataque propio del enemigo actual. Busca casillas libres en el arreglo
void lanzar_ataque_enemigo(int dano_medios)
{
    TipoAtaque tipo = enemigo_actual->tipo_ataque;

    //La ballesta son dos flechas: el dano se reparte entre las dos (2 = 1 + 1, 1 = 1 + 0)
    int cuantos = (tipo == ATAQUE_BALLESTA) ? 2 : 1;

    for (int n = 0; n < cuantos; n++)
    {
        int libre = -1;
        for (int i = 0; i < MAX_ATAQUES; i++)
        {
            if (!ataques[i].activo) { libre = i; break; }
        }

        int dano = dano_medios;
        if (tipo == ATAQUE_BALLESTA) dano = (n == 0) ? (dano_medios + 1) / 2 : dano_medios / 2;

        //Si no hubo casilla libre el ataque no se ve, pero el dano no se pierde
        if (libre == -1)
        {
            heroe.vida_medios -= dano;
            continue;
        }

        Ataque *a = &ataques[libre];
        a->tipo = tipo;
        a->inicio = (Vector2){CARA_ENEMIGO.x, CARA_ENEMIGO.y + RADIO_CARA_ENEMIGO * 0.5f};
        a->pos = a->inicio;
        a->t = 0.0f;
        a->dano_medios = dano;
        a->activo = 1;

        if (tipo == ATAQUE_LANZA)
        {
            a->velocidad = 450.0f; //lenta, para que se vea venir
            a->espera = 0.0f;
        }
        else if (tipo == ATAQUE_BALLESTA)
        {
            a->velocidad = 900.0f; //rapidas
            a->espera = 0.12f * n; //la segunda sale 0.12 s despues
        }
        else
        {
            a->velocidad = 380.0f;
            a->espera = 0.25f; //el brujo lo carga antes de lanzarlo
        }
    }
}

//Mueve el espadazo y los ataques del enemigo, y revisa sus colisiones
void actualizar_ataques(float dt)
{
    //El espadazo del heroe
    if (tiempo_tajo >= 0.0f)
    {
        tiempo_tajo += dt;

        //Mientras corta, revisamos si la punta de la espada toco la cara del enemigo (punto contra circulo)
        int cortando = tiempo_tajo >= TAJO_SUBIDA && tiempo_tajo <= TAJO_SUBIDA + TAJO_CORTE;
        if (cortando && !tajo_pego && CheckCollisionPointCircle(punta_espada(), CARA_ENEMIGO, RADIO_CARA_ENEMIGO))
        {
            tajo_pego = 1;
            sacudida_enemigo = DURACION_SACUDIDA;
            marca_corte = 0.35f;
        }

        if (tiempo_tajo > TAJO_SUBIDA + TAJO_CORTE + TAJO_REGRESO) tiempo_tajo = -1.0f; //termino
    }

    //Los ataques del enemigo
    Vector2 cara_heroe = cara_heroe_actual();
    for (int i = 0; i < MAX_ATAQUES; i++)
    {
        Ataque *a = &ataques[i]; //puntero a la casilla para no escribir ataques[i] cada vez
        if (!a->activo) continue;

        if (a->espera > 0.0f) //todavia no sale
        {
            a->espera -= dt;
            continue;
        }

        a->t += dt;
        a->pos.y = a->inicio.y + a->velocidad * a->t; //todos bajan en linea recta...
        a->pos.x = a->inicio.x;
        if (a->tipo == ATAQUE_ORBE)
        {
            a->pos.x += sinf(a->t * 12.0f) * 40.0f; //...menos el orbe, que zigzaguea con un seno
        }

        //Colision circulo contra circulo: la punta del ataque contra la cara del heroe
        float radio = (a->tipo == ATAQUE_ORBE) ? 14.0f : 6.0f;
        if (CheckCollisionCircles(a->pos, radio, cara_heroe, RADIO_CARA_HEROE))
        {
            a->activo = 0; //libera la casilla
            sacudida_heroe = DURACION_SACUDIDA;
            heroe.vida_medios -= a->dano_medios; //la vida se quita cuando el ataque LLEGA
            cambiar_expresion_heroe(EXPRESION_TRISTE, 0.7f); //y a la mascara le duele
        }
    }

    //Los tiempos de temblor y de la marca van bajando hasta 0
    if (sacudida_enemigo > 0.0f) sacudida_enemigo -= dt;
    if (sacudida_heroe > 0.0f) sacudida_heroe -= dt;
    if (marca_corte > 0.0f) marca_corte -= dt;
}

//Califica la nota actual, lanza el ataque que toque y pasa a la siguiente
//tipo: 0 = perfecto, 1 = bien, 2 = fallo
//La vida no se quita aqui: la quita el ataque del enemigo cuando choca con el heroe
void calificar_nota(int tipo)
{
    if (tipo == 0)
    {
        perfectos++;
        juicio_texto = "PERFECTO";
        juicio_color = SKYBLUE;
        iniciar_tajo(); //el heroe da un espadazo
        cambiar_expresion_heroe(EXPRESION_FELIZ, 0.5f);
    }
    else if (tipo == 1)
    {
        buenos++;
        juicio_texto = "BIEN";
        juicio_color = GREEN;
        iniciar_tajo(); //el heroe da un espadazo...
        lanzar_ataque_enemigo(1); //...pero el enemigo tambien le pega: medio corazon
        cambiar_expresion_heroe(EXPRESION_ENOJADA, 0.5f);
    }
    else
    {
        fallos++;
        juicio_texto = "FALLO";
        juicio_color = RED;
        lanzar_ataque_enemigo(2); //solo ataca el enemigo: un corazon completo
    }

    //Guardamos donde y cuando, para que el texto salga encima de esa nota y luego desaparezca
    juicio_pos = nota_de(nota_actual)->pos;
    juicio_inicio = tiempo_combate;

    nota_actual++; //la siguiente pasa a ser la actual
}

//Revisa si el jugador pico la nota actual y la califica segun que tan cerca del golpe fue
void revisar_clic(void)
{
    //Se puede picar con el clic izquierdo o con Z / X (como en osu, apuntas con el mouse y picas con el teclado)
    int pico = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_X);
    if (!pico) return;
    if (nota_actual >= total_notas()) return; //ya no quedan notas

    //Si la nota todavia no aparece, el clic no cuenta (asi no te castigamos por picar al aire)
    float falta = tiempo_de_nota(nota_actual) - tiempo_combate;
    if (falta > TIEMPO_APARICION) return;

    //El mouse tiene que estar dentro del circulo, si picas fuera no pasa nada
    if (!CheckCollisionPointCircle(GetMousePosition(), nota_de(nota_actual)->pos, RADIO_NOTA)) return;

    //Que tan lejos del golpe fue. fabsf es el valor absoluto, da igual si fue antes o despues
    float error = fabsf(falta);

    if (error <= VENTANA_PERFECTO) calificar_nota(0);
    else if (error <= VENTANA_BIEN) calificar_nota(1);
    else calificar_nota(2); //picaste demasiado pronto
}

void actualizar_combate(float dt)
{
    //Si venimos de la pausa, la cancion sigue donde se quedo
    if (musica_pausada && musica_cargada)
    {
        ResumeMusicStream(musica_combate);
        musica_pausada = 0;
    }

    //P: pausar tambien funciona en el combate (la pila guarda que estabamos peleando).
    //La cancion se pausa tambien, si no seguiria sonando y las notas se desfasarian
    if (IsKeyPressed(KEY_P))
    {
        if (musica_cargada) PauseMusicStream(musica_combate);
        musica_pausada = 1;
        pila_push(&pila, ESTADO_PAUSA);
        return;
    }

    if (musica_cargada)
    {
        //raylib necesita que cada cuadro le pidamos el siguiente pedazo de la cancion
        UpdateMusicStream(musica_combate);

        //Cuando la cancion termina raylib la detiene sola. Si llegamos aqui vivos, ganamos
        if (!IsMusicStreamPlaying(musica_combate))
        {
            ganar_combate();
            return;
        }

        //El reloj del combate ES la cancion: asi las notas nunca se desfasan de la musica
        tiempo_combate = GetMusicTimePlayed(musica_combate);
    }
    else
    {
        //Si no se encontro la cancion usamos nuestro propio reloj (y el combate no termina solo)
        tiempo_combate += dt;
    }

    //Primero el clic y luego las notas vencidas, asi si picaste justo a tiempo en este cuadro cuenta el clic
    revisar_clic();

    //El espadazo y los ataques avanzan y chocan (en la pausa no se llama esta funcion, asi que se congelan)
    actualizar_ataques(dt);

    //La mascara: cuando se acaba el tiempo de su expresion vuelve a seria.
    //Sus puntos se acercan a la expresion y se dibuja en su lienzo girando un poco de lado a lado
    if (tiempo_expresion > 0.0f)
    {
        tiempo_expresion -= dt;
        if (tiempo_expresion <= 0.0f) rostro_poner_expresion(&mascara_heroe, EXPRESION_SERIA);
    }
    rostro_actualizar(&mascara_heroe, dt);
    rostro_dibujar_en_lienzo(&mascara_heroe, sinf(tiempo_combate * 1.5f) * 12.0f);

    //Si a la nota actual ya se le paso su golpe por mas de VENTANA_BIEN y nadie la pico, es fallo.
    //Es un while porque en un cuadro muy lento podrian vencerse dos notas a la vez.
    //nota_actual < total_notas() va primero para nunca salirnos del arreglo
    while (nota_actual < total_notas() && tiempo_combate > tiempo_de_nota(nota_actual) + VENTANA_BIEN)
    {
        calificar_nota(2); //calificar_nota ya hace el nota_actual++
    }

    //Si el heroe se queda sin vida antes de que acabe la cancion, perdimos
    if (heroe.vida_medios <= 0)
    {
        perder_combate();
    }
}

//Dibuja la espada del heroe y la marca del corte sobre el enemigo
void dibujar_tajo(void)
{
    //La marca del corte: una linea diagonal sobre la cara del enemigo que se desvanece
    if (marca_corte > 0.0f)
    {
        float alpha = marca_corte / 0.35f;
        Vector2 desde = {CARA_ENEMIGO.x - 70, CARA_ENEMIGO.y - 55};
        Vector2 hasta = {CARA_ENEMIGO.x + 70, CARA_ENEMIGO.y + 55};
        DrawLineEx(desde, hasta, 8, Fade(RED, alpha)); //la herida
        DrawLineEx(desde, hasta, 3, Fade(RAYWHITE, alpha)); //el brillo del filo
    }

    //La espada solo se ve mientras sube y corta (al regresar ya la guardo)
    if (tiempo_tajo < 0.0f || tiempo_tajo > TAJO_SUBIDA + TAJO_CORTE) return;

    Vector2 mano = mano_heroe();
    float angulo = angulo_espada();

    //DrawRectanglePro dibuja un rectangulo girado. El 'origen' es el punto del rectangulo que queda en 'mano'
    //y alrededor del cual gira: lo ponemos abajo al centro, asi la hoja crece hacia arriba desde la mano
    Rectangle hoja = {mano.x, mano.y, 12, LARGO_ESPADA};
    DrawRectanglePro(hoja, (Vector2){6, LARGO_ESPADA}, angulo, (Color){220, 225, 235, 255});
    Rectangle guarda = {mano.x, mano.y, 44, 8}; //la cruz de la empunadura
    DrawRectanglePro(guarda, (Vector2){22, 4}, angulo, GOLD);

    //Mientras corta, un rastro curvo detras de la punta
    if (tiempo_tajo >= TAJO_SUBIDA)
    {
        DrawRing(mano, LARGO_ESPADA - 10, LARGO_ESPADA, 270 - ANGULO_TAJO, 270 + angulo, 30, Fade(SKYBLUE, 0.5f));
    }
}

//Dibuja los ataques del enemigo, cada uno con su forma
void dibujar_ataques_enemigo(void)
{
    for (int i = 0; i < MAX_ATAQUES; i++)
    {
        const Ataque *a = &ataques[i];
        if (!a->activo) continue;

        Vector2 p = a->pos;

        if (a->espera > 0.0f)
        {
            //Antes de salir: el orbe se carga (un anillo morado que se encoge); las flechas no se ven
            if (a->tipo == ATAQUE_ORBE)
            {
                float r = 14.0f + a->espera * 120.0f;
                DrawRing(p, r - 3, r, 0, 360, 40, Fade((Color){170, 80, 220, 255}, 0.8f));
            }
            continue;
        }

        if (a->tipo == ATAQUE_LANZA)
        {
            //El asta (una linea gruesa hacia arriba) y la punta (triangulo hacia abajo).
            //Los vertices del triangulo van en sentido antihorario, como en el corazon
            DrawLineEx((Vector2){p.x, p.y - 90}, (Vector2){p.x, p.y - 14}, 6, (Color){130, 90, 50, 255});
            DrawTriangle((Vector2){p.x - 9, p.y - 16}, p, (Vector2){p.x + 9, p.y - 16}, LIGHTGRAY);
        }
        else if (a->tipo == ATAQUE_BALLESTA)
        {
            //La flecha: mas delgada y corta, con plumas atras
            DrawLineEx((Vector2){p.x, p.y - 45}, (Vector2){p.x, p.y - 8}, 3, BEIGE);
            DrawTriangle((Vector2){p.x - 5, p.y - 10}, p, (Vector2){p.x + 5, p.y - 10}, LIGHTGRAY);
            DrawLineEx((Vector2){p.x, p.y - 45}, (Vector2){p.x - 6, p.y - 54}, 2, RED);
            DrawLineEx((Vector2){p.x, p.y - 45}, (Vector2){p.x + 6, p.y - 54}, 2, RED);
        }
        else
        {
            //El orbe: estela con sus posiciones anteriores (mismo seno, tiempos de antes) y la esfera brillante
            Color morado = (Color){170, 80, 220, 255};
            for (int k = 4; k >= 1; k--)
            {
                float tk = a->t - k * 0.03f;
                if (tk < 0.0f) continue;
                Vector2 atras = {a->inicio.x + sinf(tk * 12.0f) * 40.0f, a->inicio.y + a->velocidad * tk};
                DrawCircleV(atras, 14.0f * (1.0f - 0.15f * k), Fade(morado, 0.5f - 0.1f * k));
            }
            DrawCircleV(p, 14.0f, morado);
            DrawCircleV(p, 6.0f, (Color){240, 210, 255, 255});
        }
    }
}

//Dibuja un "retrato" con marco, la cara y el nombre debajo.
//Si 'cara' no es NULL se pega el rostro 3D (su lienzo); si es NULL, una cara provisional
void dibujar_retrato(Rectangle r, const char *nombre, Color color_cara, const Rostro *cara)
{
    DrawRectangleRec(r, (Color){25, 25, 35, 255}); //fondo del marco
    DrawRectangleLinesEx(r, 3, PINK); //borde del marco

    float cx = r.x + r.width / 2;
    float cy = r.y + r.height / 2 - 10;
    float radio = r.height * 0.32f;

    if (cara != NULL)
    {
        //El lienzo es una textura donde ya se dibujo el rostro en 3D. Se pega en un cuadrado centrado.
        //El alto del rectangulo de origen va en negativo porque las render textures quedan de cabeza
        float lado = r.height * 0.85f;
        Rectangle origen = {0, 0, (float)cara->lienzo.texture.width, -(float)cara->lienzo.texture.height};
        Rectangle destino = {cx - lado / 2, cy - lado / 2, lado, lado};
        DrawTexturePro(cara->lienzo.texture, origen, destino, (Vector2){0, 0}, 0.0f, WHITE);
    }
    else
    {
        //Cara provisional: un circulo con dos ojos, centrada en el marco
        DrawCircle((int)cx, (int)cy, radio, color_cara);
        DrawCircle((int)(cx - radio * 0.35f), (int)(cy - radio * 0.15f), radio * 0.12f, BLACK);
        DrawCircle((int)(cx + radio * 0.35f), (int)(cy - radio * 0.15f), radio * 0.12f, BLACK);
    }

    //Nombre centrado abajo del marco
    DrawText(nombre, (int)(cx - MeasureText(nombre, 22) / 2), (int)(r.y + r.height - 28), 22, RAYWHITE);
}

//Dibuja la nota n: el circulo que se pica y el anillo que se va cerrando hacia el
void dibujar_nota(int n)
{
    //Cuanto falta para el golpe. Si falta mas que TIEMPO_APARICION, todavia no se ve
    float falta = tiempo_de_nota(n) - tiempo_combate;
    if (falta > TIEMPO_APARICION) return;

    //progreso va de 0 (acaba de aparecer) a 1 (es el momento exacto de picarla)
    float progreso = 1.0f - falta / TIEMPO_APARICION;
    if (progreso > 1.0f) progreso = 1.0f; //ya paso el golpe: el anillo se queda pegado al circulo

    //El anillo empieza en 3 radios y se cierra hasta 1 radio justo en el golpe
    //(es la misma formula del lerp de la camara: inicio + (fin - inicio) * t)
    float radio_anillo = RADIO_NOTA * 3.0f + (RADIO_NOTA - RADIO_NOTA * 3.0f) * progreso;

    //La nota aparece transparente y se va haciendo solida (Fade cambia el alpha de un color)
    float alpha = progreso;

    //La actual (la que toca picar) va en rosa, las demas en morado
    Color color_circulo = (n == nota_actual) ? PINK : (Color){150, 90, 200, 255};
    Vector2 pos = nota_de(n)->pos;

    DrawCircleV(pos, RADIO_NOTA, Fade(color_circulo, alpha));
    DrawCircleLinesV(pos, RADIO_NOTA, Fade(RAYWHITE, alpha)); //borde blanco
    DrawRing(pos, radio_anillo - 3, radio_anillo, 0, 360, 40, Fade(RAYWHITE, alpha)); //anillo de 3 px de grueso

    //El numerito es su lugar en la partitura (1, 2, 3...)
    const char *texto = TextFormat("%d", n + 1);
    DrawText(texto, (int)(pos.x - MeasureText(texto, 40) / 2), (int)(pos.y - 20), 40, Fade(RAYWHITE, alpha));
}

//Dibuja todas las notas que ya se ven
void dibujar_notas(void)
{
    //Si ya pasaron todas las notas no hay nada que dibujar
    if (nota_actual >= total_notas()) return;

    //Buscamos la ultima nota visible: avanzamos mientras la siguiente exista y ya este a menos de TIEMPO_APARICION
    int ultima = nota_actual;
    while (ultima + 1 < total_notas() && tiempo_de_nota(ultima + 1) - tiempo_combate <= TIEMPO_APARICION)
    {
        ultima++;
    }

    //Las dibujamos AL REVES (de la ultima a la actual) para que la actual quede encima de las demas.
    //Con un arreglo esto es facil porque podemos ir a cualquier indice
    for (int n = ultima; n >= nota_actual; n--)
    {
        dibujar_nota(n);
    }
}

//Dibuja el texto del ultimo juicio: sube un poco y se desvanece en DURACION_JUICIO segundos
void dibujar_juicio(void)
{
    if (juicio_texto == NULL) return;

    float t = (tiempo_combate - juicio_inicio) / DURACION_JUICIO; //va de 0 a 1
    if (t > 1.0f) return; //ya se termino de ver

    float alpha = 1.0f - t; //se va haciendo transparente
    int y = (int)(juicio_pos.y - RADIO_NOTA - 30 - t * 30); //arranca arriba de la nota y sube 30 px
    int x = (int)(juicio_pos.x - MeasureText(juicio_texto, 30) / 2);
    DrawText(juicio_texto, x, y, 30, Fade(juicio_color, alpha));
}

void dibujar_combate(void)
{
    //Fondo del combate (morado oscuro para que se note que ya no estamos explorando)
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){35, 20, 45, 255});

    //Lado izquierdo: arriba el enemigo y abajo el heroe (mas chico)
    //Si alguien recibio un golpe, su retrato tiembla: lo movemos a los lados con un seno que se apaga
    Rectangle marco_enemigo = MARCO_ENEMIGO;
    Rectangle marco_heroe = MARCO_HEROE;
    marco_heroe.y += desplazamiento_heroe(); //la embestida sube el retrato del heroe
    if (sacudida_enemigo > 0.0f) marco_enemigo.x += sinf(sacudida_enemigo * 80.0f) * 8.0f * (sacudida_enemigo / DURACION_SACUDIDA);
    if (sacudida_heroe > 0.0f) marco_heroe.x += sinf(sacudida_heroe * 80.0f) * 8.0f * (sacudida_heroe / DURACION_SACUDIDA);
    dibujar_retrato(marco_enemigo, enemigo_actual->nombre, enemigo_actual->color, NULL); //los guardias aun no tienen rostro

    //Destello rojo encima del retrato del enemigo si lo golpearon (mas fuerte justo al chocar)
    if (sacudida_enemigo > 0.0f) DrawRectangleRec(marco_enemigo, Fade(RED, 0.35f * sacudida_enemigo / DURACION_SACUDIDA));

    //Barra de progreso de la cancion debajo del retrato del enemigo (cuando se llena, el enemigo cae).
    //El ancho de la parte rosa es proporcional a lo que ya sono: ancho_total * tiempo / duracion
    Rectangle barra = {40, 355, 320, 22};
    float duracion = musica_cargada ? GetMusicTimeLength(musica_combate) : 0.0f;
    float proporcion = (duracion > 0.0f) ? tiempo_combate / duracion : 0.0f; //nunca dividimos entre 0
    if (proporcion > 1.0f) proporcion = 1.0f;
    DrawRectangleRec(barra, (Color){70, 70, 80, 255}); //fondo gris (lo que falta)
    DrawRectangle((int)barra.x, (int)barra.y, (int)(barra.width * proporcion), (int)barra.height, PINK);
    DrawRectangleLinesEx(barra, 2, RAYWHITE);

    //Texto "0:12 / 0:43" centrado en la barra. %02d pone un 0 a la izquierda si el numero tiene 1 cifra
    int seg = (int)tiempo_combate;
    int seg_total = (int)duracion;
    const char *texto_tiempo = TextFormat("%d:%02d / %d:%02d", seg / 60, seg % 60, seg_total / 60, seg_total % 60);
    DrawText(texto_tiempo, (int)(barra.x + barra.width / 2 - MeasureText(texto_tiempo, 20) / 2), (int)barra.y + 2, 20, RAYWHITE);

    //El retrato del heroe va despues de la barra: en la embestida sube y debe quedar encima de ella
    dibujar_retrato(marco_heroe, "Heroe", (Color){200, 60, 60, 255}, &mascara_heroe);
    if (sacudida_heroe > 0.0f) DrawRectangleRec(marco_heroe, Fade(RED, 0.35f * sacudida_heroe / DURACION_SACUDIDA));

    //Los corazones del heroe debajo de su retrato
    dibujar_hud(90.0f, 635.0f);

    //Los ataques van encima de los retratos y la barra
    dibujar_ataques_enemigo();
    dibujar_tajo();

    //Lado derecho: el area donde aparecen los circulos del juego de ritmo
    DrawRectangleRec(AREA_RITMO, (Color){20, 12, 28, 255});
    DrawRectangleLinesEx(AREA_RITMO, 3, PINK);

    //Los circulos van dentro del area. BeginScissorMode recorta lo que se salga del rectangulo
    BeginScissorMode((int)AREA_RITMO.x, (int)AREA_RITMO.y, (int)AREA_RITMO.width, (int)AREA_RITMO.height);
        dibujar_notas();
        dibujar_juicio();
    EndScissorMode();

    //Antes de que aparezca la primera nota avisamos que se prepare
    if (tiempo_combate < tiempo_de_nota(0) - TIEMPO_APARICION)
    {
        const char *aviso = "Preparate...";
        DrawText(aviso, (int)(AREA_RITMO.x + AREA_RITMO.width / 2 - MeasureText(aviso, 40) / 2), 330, 40, RAYWHITE);
    }

    //Contadores y controles arriba del area
    DrawText(TextFormat("Perfectos: %d   Bien: %d   Fallos: %d", perfectos, buenos, fallos), (int)AREA_RITMO.x + 15, (int)AREA_RITMO.y + 12, 20, RAYWHITE);
    DrawText("Clic / Z / X: picar   P: pausa", (int)AREA_RITMO.x + 15, (int)AREA_RITMO.y + 36, 20, GRAY);

    //Si no se encontro la cancion lo avisamos en rojo (casi siempre es porque la ruta esta mal)
    if (!musica_cargada)
    {
        DrawText(TextFormat("No se encontro la cancion: %s", enemigo_actual->partitura->archivo_musica),
                 (int)AREA_RITMO.x + 15, (int)(AREA_RITMO.y + AREA_RITMO.height) - 35, 20, RED);
    }
}


//Estado: TUTORIAL
//Son 5 pantallas que explican el combate, cada una con una animacion que se repite.
//Enter, espacio o clic: siguiente. Retroceso: anterior. S: saltar todo

//Quita el tutorial de la pila y empieza el combate contra el enemigo que lo activo
void terminar_tutorial(void)
{
    tutorial_visto = 1;
    pila_pop(&pila); //sale TUTORIAL y queda EXPLORACION arriba
    iniciar_combate(enemigo_tutorial); //y encima entra el COMBATE
    enemigo_tutorial = NULL;
}

void actualizar_tutorial(float dt)
{
    tiempo_tutorial += dt;

    //Siguiente pantalla (en la ultima, empieza el combate)
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (pantalla_tutorial < NUM_PANTALLAS_TUTORIAL - 1)
        {
            pantalla_tutorial++;
            tiempo_tutorial = 0.0f; //cada pantalla empieza su animacion desde cero
        }
        else
        {
            terminar_tutorial();
        }
    }
    //Pantalla anterior
    else if (IsKeyPressed(KEY_BACKSPACE) && pantalla_tutorial > 0)
    {
        pantalla_tutorial--;
        tiempo_tutorial = 0.0f;
    }
    //Saltar el tutorial completo
    else if (IsKeyPressed(KEY_S))
    {
        terminar_tutorial();
    }
}

//Dibuja un circulo de ejemplo con su anillo. 'progreso' va de 0 (aparece) a 1 (momento de picar)
void dibujar_circulo_ejemplo(Vector2 pos, float progreso)
{
    float radio_anillo = RADIO_NOTA * 3.0f + (RADIO_NOTA - RADIO_NOTA * 3.0f) * progreso; //el mismo lerp del combate
    DrawCircleV(pos, RADIO_NOTA, Fade(PINK, progreso));
    DrawCircleLinesV(pos, RADIO_NOTA, Fade(RAYWHITE, progreso));
    DrawRing(pos, radio_anillo - 3, radio_anillo, 0, 360, 40, Fade(RAYWHITE, progreso));
}

//La animacion de cada pantalla. (cx, cy) es el centro de la zona de la animacion
void dibujar_demo_tutorial(int pantalla, float t, float cx, float cy)
{
    if (pantalla == 0)
    {
        //Una barra de cancion que se llena en 4 segundos y vuelve a empezar.
        //fmodf es el residuo con decimales: fmodf(5.5, 4) = 1.5, asi la animacion se repite sola
        float proporcion = fmodf(t, 4.0f) / 4.0f;
        Rectangle barra = {cx - 250, cy - 15, 500, 30};
        DrawRectangleRec(barra, (Color){70, 70, 80, 255});
        DrawRectangle((int)barra.x, (int)barra.y, (int)(barra.width * proporcion), (int)barra.height, PINK);
        DrawRectangleLinesEx(barra, 2, RAYWHITE);

        //Cuando la barra se llena aparece el aviso
        if (proporcion > 0.85f)
        {
            const char *texto = "Enemigo derrotado!";
            DrawText(texto, (int)(cx - MeasureText(texto, 30) / 2), (int)(cy + 35), 30, SKYBLUE);
        }
    }
    else if (pantalla == 1)
    {
        //Un ciclo de 2 segundos: el anillo se cierra en 1.5 s y en el segundo 1.5 "picamos"
        float ciclo = fmodf(t, 2.0f);
        float progreso = ciclo / 1.5f;
        if (progreso > 1.0f) progreso = 1.0f;

        Vector2 pos = {cx, cy};
        if (ciclo < 1.5f)
        {
            dibujar_circulo_ejemplo(pos, progreso);
        }
        else
        {
            //Ya se pico: un destello que crece y el texto de PERFECTO
            float d = (ciclo - 1.5f) / 0.5f; //de 0 a 1 en el medio segundo que queda
            DrawCircleLinesV(pos, RADIO_NOTA + d * 40, Fade(SKYBLUE, 1.0f - d));
            DrawText("PERFECTO", (int)(cx - MeasureText("PERFECTO", 30) / 2), (int)(cy - RADIO_NOTA - 40 - d * 20), 30, Fade(SKYBLUE, 1.0f - d));
        }

        //El "mouse": un triangulo que esta encima del circulo
        DrawTriangle((Vector2){cx + 10, cy + 5}, (Vector2){cx + 14, cy + 30}, (Vector2){cx + 28, cy + 22}, RAYWHITE);
    }
    else if (pantalla == 2)
    {
        //Los tres juicios lado a lado, cada uno con el corazon que te deja
        const char *nombres[3] = {"PERFECTO", "BIEN", "FALLO"};
        const char *efectos[3] = {"no pierdes vida", "-1/2 corazon", "-1 corazon"};
        Color colores[3] = {SKYBLUE, GREEN, RED};
        int medios_que_quedan[3] = {2, 1, 0}; //lleno, medio y vacio

        for (int i = 0; i < 3; i++)
        {
            float x = cx + (i - 1) * 230; //uno a la izquierda, uno al centro y uno a la derecha
            DrawText(nombres[i], (int)(x - MeasureText(nombres[i], 30) / 2), (int)(cy - 60), 30, colores[i]);

            //Un solo corazon, centrado debajo del nombre
            dibujar_corazon_vida(x - 18, cy - 10, 36, medios_que_quedan[i]);

            DrawText(efectos[i], (int)(x - MeasureText(efectos[i], 20) / 2), (int)(cy + 40), 20, LIGHTGRAY);
        }
    }
    else if (pantalla == 3)
    {
        //Los corazones se van vaciando: medio corazon cada medio segundo y luego vuelven a llenarse
        int medios = VIDA_MAX_MEDIOS - ((int)(t * 2.0f) % (VIDA_MAX_MEDIOS + 1));
        float ancho = 5 * 36 + 4 * 8; //5 corazones de 36 px con 8 px entre ellos
        dibujar_vidas(cx - ancho / 2, cy - 18, medios);

        if (medios == 0)
        {
            DrawText("Perdiste", (int)(cx - MeasureText("Perdiste", 30) / 2), (int)(cy + 35), 30, RED);
        }
    }
    else
    {
        //Un circulo que late al ritmo de la cancion del tutorial (100 BPM = un latido cada 0.6 s)
        float latido = fmodf(t, 0.6f) / 0.6f; //de 0 a 1 en cada beat
        float radio = RADIO_NOTA * (1.0f + 0.25f * (1.0f - latido));
        DrawCircleV((Vector2){cx, cy}, radio, PINK);
        DrawText("GO", (int)(cx - MeasureText("GO", 40) / 2), (int)(cy - 20), 40, RAYWHITE);
    }
}

void dibujar_tutorial(void)
{
    //Fondo igual al del combate para que se sienta parte de el
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){35, 20, 45, 255});

    //El panel del centro
    Rectangle panel = {190, 90, 900, 540};
    DrawRectangleRec(panel, (Color){20, 12, 28, 255});
    DrawRectangleLinesEx(panel, 3, PINK);

    //Cada pantalla aparece poco a poco (en 0.3 s) para que el cambio no sea brusco
    float alpha = tiempo_tutorial / 0.3f;
    if (alpha > 1.0f) alpha = 1.0f;

    const PantallaTutorial *p = &PANTALLAS_TUTORIAL[pantalla_tutorial];
    float cx = panel.x + panel.width / 2;

    DrawText("TUTORIAL", (int)(cx - MeasureText("TUTORIAL", 20) / 2), (int)panel.y + 20, 20, GRAY);
    DrawText(p->titulo, (int)(cx - MeasureText(p->titulo, 40) / 2), (int)panel.y + 55, 40, Fade(PINK, alpha));
    DrawText(p->linea1, (int)(cx - MeasureText(p->linea1, 24) / 2), (int)panel.y + 120, 24, Fade(RAYWHITE, alpha));
    DrawText(p->linea2, (int)(cx - MeasureText(p->linea2, 24) / 2), (int)panel.y + 155, 24, Fade(RAYWHITE, alpha));

    //La animacion va en medio del panel
    dibujar_demo_tutorial(pantalla_tutorial, tiempo_tutorial, cx, panel.y + 320);

    //Puntitos abajo: uno por pantalla, el actual en rosa
    for (int i = 0; i < NUM_PANTALLAS_TUTORIAL; i++)
    {
        float x = cx + (i - (NUM_PANTALLAS_TUTORIAL - 1) / 2.0f) * 30;
        DrawCircle((int)x, (int)(panel.y + panel.height - 70), 7, (i == pantalla_tutorial) ? PINK : (Color){80, 80, 95, 255});
    }

    //Controles (en la ultima pantalla Enter ya empieza el combate)
    const char *ayuda = (pantalla_tutorial == NUM_PANTALLAS_TUTORIAL - 1)
        ? "Enter: empezar el combate   Retroceso: anterior"
        : "Enter o clic: siguiente   Retroceso: anterior   S: saltar";
    DrawText(ayuda, (int)(cx - MeasureText(ayuda, 20) / 2), (int)(panel.y + panel.height - 40), 20, GRAY);
}


//Estado: RESULTADO
//La pantalla de VICTORIA o DERROTA. Si venimos de un combate muestra los puntos.
//Los puntos se calculan igual que en la base de datos: perfecto 300, bien 100, fallo 0

int calcular_puntaje(void)
{
    return perfectos * 300 + buenos * 100;
}

//Precision en porcentaje: los puntos que hiciste entre los que pudiste hacer si todo fuera perfecto
float calcular_precision(void)
{
    int total = perfectos + buenos + fallos;
    if (total == 0) return 0.0f; //sin notas no dividimos entre 0
    return (float)calcular_puntaje() / (float)(total * 300) * 100.0f;
}

//La letra segun la precision (la misma tabla que en la base de datos)
const char *calcular_calificacion(float precision)
{
    if (precision >= 95.0f) return "S";
    if (precision >= 90.0f) return "A";
    if (precision >= 80.0f) return "B";
    if (precision >= 70.0f) return "C";
    return "D";
}

void actualizar_resultado(float dt)
{
    tiempo_resultado += dt;

    //Esperamos 1 segundo antes de aceptar Enter o clic. Si no, el ultimo clic que diste en el combate
    //(o uno justo despues) cerraria la pantalla antes de que alcances a verla
    if (tiempo_resultado < 1.0f) return;

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        pila_pop(&pila); //queda arriba lo de abajo: EXPLORACION si ganamos, MENU si perdimos
    }
}

//Dibuja un renglon de la tabla de puntos. 'aparece' es el segundo en que empieza a verse
void dibujar_renglon(const char *nombre, const char *valor, Color color, float y, float aparece)
{
    float alpha = (tiempo_resultado - aparece) / 0.3f; //tarda 0.3 s en aparecer
    if (alpha <= 0.0f) return;
    if (alpha > 1.0f) alpha = 1.0f;

    DrawText(nombre, 420, (int)y, 30, Fade(LIGHTGRAY, alpha));
    DrawText(valor, 760 - MeasureText(valor, 30), (int)y, 30, Fade(color, alpha)); //alineado a la derecha
}

void dibujar_resultado(void)
{
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){35, 20, 45, 255});

    //Titulo: aparece y "cae" un poco en 0.5 s
    float t = tiempo_resultado / 0.5f;
    if (t > 1.0f) t = 1.0f;
    const char *titulo = resultado_gano ? "VICTORIA" : "DERROTA";
    Color color_titulo = resultado_gano ? SKYBLUE : RED;
    int y_titulo = (int)(60 + 30 * t); //baja de 60 a 90
    DrawText(titulo, ANCHO_VENTANA / 2 - MeasureText(titulo, 80) / 2, y_titulo, 80, Fade(color_titulo, t));

    //Subtitulo
    const char *sub;
    if (!resultado_con_puntos) sub = "Te quedaste sin corazones";
    else if (resultado_gano) sub = TextFormat("Derrotaste a %s", resultado_enemigo);
    else sub = TextFormat("%s te derroto", resultado_enemigo);
    DrawText(sub, ANCHO_VENTANA / 2 - MeasureText(sub, 28) / 2, 190, 28, Fade(RAYWHITE, t));

    //Los puntos del combate: cada renglon aparece 0.25 s despues del anterior
    if (resultado_con_puntos)
    {
        float precision = calcular_precision();
        dibujar_renglon("Perfectos", TextFormat("%d", perfectos), SKYBLUE, 270, 0.6f);
        dibujar_renglon("Bien", TextFormat("%d", buenos), GREEN, 315, 0.85f);
        dibujar_renglon("Fallos", TextFormat("%d", fallos), RED, 360, 1.1f);
        dibujar_renglon("Puntaje", TextFormat("%d", calcular_puntaje()), PINK, 425, 1.35f);
        dibujar_renglon("Precision", TextFormat("%.1f%%", precision), PINK, 470, 1.6f); //%% imprime un %

        //La calificacion grande a la derecha, al final de todo
        float a = (tiempo_resultado - 1.9f) / 0.3f;
        if (a > 0.0f)
        {
            if (a > 1.0f) a = 1.0f;
            const char *letra = calcular_calificacion(precision);
            DrawText("Calificacion", 880 - MeasureText("Calificacion", 24) / 2, 275, 24, Fade(LIGHTGRAY, a));
            DrawText(letra, 880 - MeasureText(letra, 160) / 2, 310, 160, Fade(PINK, a));
        }
    }

    //Instrucciones (solo cuando ya se puede cerrar)
    if (tiempo_resultado >= 1.0f)
    {
        const char *ayuda = resultado_gano ? "Enter: continuar" : "Enter: volver al menu";
        DrawText(ayuda, ANCHO_VENTANA / 2 - MeasureText(ayuda, 24) / 2, 600, 24, GRAY);
    }
}


//Estado: PAUSA

void actualizar_pausa(void)
{
    //P: continuar. Quitamos PAUSA y queda arriba el estado que estaba debajo (la exploracion)
    if (IsKeyPressed(KEY_P))
    {
        pila_pop(&pila);
    }
    //M: regresar al menu principal. Vaciamos toda la pila y dejamos solo el MENU
    else if (IsKeyPressed(KEY_M))
    {
        pila_vaciar(&pila);
        pila_push(&pila, ESTADO_MENU);
    }
}

void dibujar_pausa(void)
{
    //Un rectangulo negro semitransparente encima del juego congelado.
    //El ultimo numero del color (160) es la transparencia: 0 = invisible, 255 = solido
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){0, 0, 0, 160});

    const char *titulo = "PAUSA";
    DrawText(titulo, ANCHO_VENTANA / 2 - MeasureText(titulo, 60) / 2, 280, 60, PINK);

    const char *ayuda = "P: continuar     M: menu principal";
    DrawText(ayuda, ANCHO_VENTANA / 2 - MeasureText(ayuda, 24) / 2, 370, 24, RAYWHITE);
}


//Estado: MENU

//Devuelve el rectangulo de la pantalla que ocupa el boton numero i.
//Lo usamos para dibujar el boton y para saber si el mouse esta encima de el.
Rectangle rect_opcion(int i)
{
    //x: centrado (mitad de la ventana menos la mitad del ancho del boton)
    //y: el primer boton en 330 y cada uno 70 pixeles mas abajo que el anterior
    return (Rectangle){ANCHO_VENTANA / 2 - 160, 330 + i * 70, 320, 54};
}

//Hace lo que dice la opcion que se eligio
void elegir_opcion(int opcion)
{
    if (opcion == 0) //Iniciar historia
    {
        pila_push(&pila, ESTADO_CINEMATICA); //metemos la cinematica encima del menu
    }
    else if (opcion == 1) //Jugar
    {
        reiniciar_mundo(); //el heroe empieza de nuevo en el centro
        pila_push(&pila, ESTADO_EXPLORACION); //metemos la exploracion encima del menu
    }
    else //Salir
    {
        salir = 1;
    }
}

void actualizar_menu(void)
{
    //Teclado: flechas o W/S para moverse entre opciones.
    //El % (modulo) hace que al bajar desde la ultima regrese a la primera, y al reves.
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
    {
        opcion_menu = (opcion_menu + 1) % NUM_OPCIONES;
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
    {
        opcion_menu = (opcion_menu + NUM_OPCIONES - 1) % NUM_OPCIONES;
    }

    //Enter o espacio eligen la opcion seleccionada
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
    {
        elegir_opcion(opcion_menu);
    }

    //Mouse: si esta encima de un boton lo selecciona, y si da clic lo elige
    Vector2 mouse = GetMousePosition();
    for (int i = 0; i < NUM_OPCIONES; i++)
    {
        if (CheckCollisionPointRec(mouse, rect_opcion(i))) //el punto del mouse esta dentro del boton?
        {
            opcion_menu = i;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                elegir_opcion(i);
            }
        }
    }
}

void dibujar_menu(void)
{
    //Titulo centrado: MeasureText dice cuantos pixeles mide el texto, y le restamos la mitad al centro
    const char *titulo = "OSU ADVENTURE";
    DrawText(titulo, ANCHO_VENTANA / 2 - MeasureText(titulo, 70) / 2, 150, 70, PINK);

    const char *subtitulo = "La mascara de la mala suerte";
    DrawText(subtitulo, ANCHO_VENTANA / 2 - MeasureText(subtitulo, 24) / 2, 235, 24, LIGHTGRAY);

    //Los botones
    for (int i = 0; i < NUM_OPCIONES; i++)
    {
        Rectangle r = rect_opcion(i);
        int elegida = (i == opcion_menu); //1 si este es el boton seleccionado

        //Fondo y borde del boton (morado y dorado si esta seleccionado, gris si no)
        DrawRectangleRec(r, elegida ? (Color){90, 60, 140, 255} : (Color){50, 50, 65, 255});
        DrawRectangleLinesEx(r, 2, elegida ? PINK : GRAY);

        //Texto del boton centrado dentro del rectangulo
        int ancho_texto = MeasureText(OPCIONES_MENU[i], 28);
        DrawText(OPCIONES_MENU[i], (int)(r.x + r.width / 2 - ancho_texto / 2), (int)(r.y + 13), 28, elegida ? PINK : RAYWHITE);
    }

    DrawText("Flechas o mouse para elegir, Enter para aceptar", 10, ALTO_VENTANA - 30, 20, GRAY);
}


//Estado: CINEMATICA
//Por ahora solo muestra un aviso, la cinematica de verdad se hace despues

void actualizar_cinematica(void)
{
    //Enter o ESC quitan la cinematica de la pila y queda el menu en el tope
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE))
    {
        pila_pop(&pila);
    }
}

void dibujar_cinematica(void)
{
    const char *aviso = "Aqui ira la cinematica";
    DrawText(aviso, ANCHO_VENTANA / 2 - MeasureText(aviso, 40) / 2, 320, 40, RAYWHITE);

    const char *ayuda = "Enter: regresar al menu";
    DrawText(ayuda, ANCHO_VENTANA / 2 - MeasureText(ayuda, 20) / 2, 380, 20, GRAY);
}


//Dibujar cualquier estado
//Lo pasamos a una funcion para poder dibujar tambien el estado que esta debajo de la pausa
void dibujar_estado(Estado estado)
{
    switch (estado)
    {
        case ESTADO_MENU: dibujar_menu(); break;
        case ESTADO_CINEMATICA: dibujar_cinematica(); break;
        case ESTADO_EXPLORACION: dibujar_exploracion(); break;
        case ESTADO_COMBATE: dibujar_combate(); break;
        case ESTADO_TUTORIAL: dibujar_tutorial(); break;
        case ESTADO_RESULTADO: dibujar_resultado(); break;
        case ESTADO_PAUSA:
            //Primero dibujamos el estado de abajo (congelado) y despues el aviso de pausa encima
            dibujar_estado(pila_debajo(&pila));
            dibujar_pausa();
            break;
    }
}


//Main
int main(void)
{
    //Crea la ventana y el contexto de OpenGL
    InitWindow(ANCHO_VENTANA, ALTO_VENTANA, "Osu Adventure");

    //60 fps para que se vea fluido
    SetTargetFPS(60);

    //Prendemos la bocina: sin esto ninguna cancion suena
    InitAudioDevice();

    //Nos cambiamos a la carpeta del proyecto (juego.exe esta en build/, asi que subimos una carpeta).
    //Asi la ruta "assets/musica/..." funciona aunque abran el .exe con doble clic
    ChangeDirectory(GetApplicationDirectory());
    ChangeDirectory("..");

    //El rostro: el grafo se construye una vez, y la mascara del heroe genera su textura y su lienzo
    //(tiene que ser despues de InitWindow, porque las texturas viven en la tarjeta de video)
    rostro_iniciar_grafo();
    rostro_imprimir_resumen();
    rostro_crear(&mascara_heroe, 1);

    //Por defecto raylib cierra la ventana con ESC. Lo quitamos para que solo se salga con la opcion "Salir"
    SetExitKey(KEY_NULL);

    //Ponemos al heroe y a la camara en su lugar
    reiniciar_mundo();

    //Creamos la pila vacia y metemos el primer estado: el juego arranca en el menu principal
    pila_iniciar(&pila);
    pila_push(&pila, ESTADO_MENU);

    //Este es el ciclo principal del juego y se repite hasta cerrar la ventana o elegir "Salir"
    //Es decir nuestro GlutMainLoop pero con raylib
    while (!WindowShouldClose() && !salir)
    {
        //Tiempo que tardo el ultimo cuadro (en segundos, ~0.016 a 60 FPS).
        //Multiplicar por dt hace que la velocidad sea igual en cualquier PC.
        float dt = GetFrameTime();

        //1.ACTUALIZAR
        //Solo se actualiza el estado que esta arriba (en el tope) de la pila
        switch (pila_tope(&pila))
        {
            case ESTADO_MENU: actualizar_menu(); break;
            case ESTADO_CINEMATICA: actualizar_cinematica(); break;
            case ESTADO_EXPLORACION: actualizar_exploracion(dt); break;
            case ESTADO_PAUSA: actualizar_pausa(); break;
            case ESTADO_COMBATE: actualizar_combate(dt); break;
            case ESTADO_TUTORIAL: actualizar_tutorial(dt); break;
            case ESTADO_RESULTADO: actualizar_resultado(dt); break;
            default: break; //los demas estados todavia no tienen funcion
        }

        //2.DIBUJAR
        BeginDrawing();

            ClearBackground((Color){30, 30, 40, 255}); //El fondo (Azul oscuro)

            //Igual que al actualizar, solo se dibuja el estado del tope
            dibujar_estado(pila_tope(&pila));

            DrawFPS(ANCHO_VENTANA - 90, 10);

        EndDrawing();
    }

    //Antes de salir liberamos la memoria de la pila (cada push hizo un malloc)
    pila_vaciar(&pila);
    detener_musica(); //si saliste con una cancion cargada, la liberamos
    rostro_destruir(&mascara_heroe);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
