//Librerias
#include "raylib.h"
#include <math.h>
#include <stdio.h> //para NULL y printf
#include <string.h> //para strcmp
#include <stdlib.h> //para abs
#include "pila_estados.h" //pila de estados del juego
#include "rostro.h" //rostro como grafo (mascara del heroe)
#include "caballero.h" //el heroe en 3D del mapa
#include "cinematica.h" //las cinematicas de inicio y final (comic)
#include "cuenta.h" //entrar con cuenta y subir la partida (puente de Python)
#include "texto.h" //las fuentes Cinzel y MedievalSharp
#include "libre.h" //modo libre con los mapas de la pagina
#include "rlgl.h" //rlPushMatrix y rlRotatef (la palanca)
#include "luz.h" //iluminacion, materiales y piezas con luz
#include "nivel.h" //niveles leidos de .txt en una lista ligada
#include "partitura.h" //partituras leidas de .txt (arreglo de notas por cancion)
#include "partida.h" //resultados de cada nivel y el JSON para la base de datos

//Constantes de la ventana
#define ANCHO_VENTANA 1280
#define ALTO_VENTANA 720

//Constantes de los niveles
#define LISTA_NIVELES "assets/niveles/lista.txt" //el orden de los niveles
#define CURA_POCION 2 //una pocion cura un corazon (2 medios)
#define DURACION_AVISO 2.5f //segundos que se ve un aviso en pantalla
#define MARGEN_FONDO 14.0f //cuanto se extiende el pasto alrededor del patio
#define MARGEN_FONDO_INTERIOR 9.0f //cuanto se extiende el castillo alrededor de los niveles de adentro
#define NUM_ARBOLES_FONDO 24 //arboles de adorno fuera del patio
#define PROFUNDIDAD_CASTILLO 10.0f //que tan largo es el castillo detras de la fachada del patio
#define ALTO_CASTILLO 3.6f

//Iluminacion. Afuera (patio): LUZ_AMBIENTE y SOL_INTENSIDAD. Adentro del castillo: las de INTERIOR.
//Las antorchas se ponen con una A en los muros del .txt
#define LUZ_AMBIENTE 0.30f
#define SOL_DIRECCION (Vector3){0.2f, 1.0f, 0.5f} //de donde viene el sol
#define SOL_COLOR (Color){255, 244, 220, 255}
#define SOL_INTENSIDAD 0.65f
#define SOL_VELOCIDAD 0.35f //radianes por segundo cuando el sol gira (una vuelta en 18 s)
#define SOL_ALTURA 0.8f //que tan arriba va el sol al girar
#define LUZ_AMBIENTE_INTERIOR 0.22f
#define SOL_INTENSIDAD_INTERIOR 0.15f
#define ANTORCHA_COLOR (Color){255, 140, 50, 255}
#define ANTORCHA_INTENSIDAD 1.3f
#define ANTORCHA_ALCANCE 7.0f //a esta distancia ya no ilumina

//Vida del heroe en medios corazones (10 = 5 corazones)
#define VIDA_MAX_MEDIOS 10

//Constantes del combate de ritmo
#define TIEMPO_APARICION 1.0f //segundos antes del golpe en que aparece la nota
#define RADIO_NOTA 45.0f

#define VENTANA_PERFECTO 0.08f //error maximo para perfecto
#define VENTANA_BIEN 0.18f //error maximo para bien
#define DURACION_JUICIO 0.6f //cuanto se ve el texto PERFECTO/BIEN/FALLO

//Constantes de los ataques
#define MAX_ATAQUES 16 //ataques del enemigo volando al mismo tiempo

//Espadazo del heroe: sube, corta y regresa
#define TAJO_SUBIDA 0.12f
#define TAJO_CORTE 0.12f
#define TAJO_REGRESO 0.16f
#define TAJO_ALTURA 120.0f
#define LARGO_ESPADA 130.0f
#define ANGULO_TAJO 60.0f
#define DURACION_SACUDIDA 0.25f //tiempo que tiembla un retrato al recibir golpe


//Estructuras
typedef struct Heroe
{
    Vector3 pos;
    float tam; //lado del cubo de colision
    float velocidad; //unidades por segundo
    int vida_medios; //10 = 5 corazones
    AnimCaballero anim; //giro y animacion del caballero
} Heroe;

//Pared, TipoPared y TipoAtaque ahora estan en nivel.h (los usa el lector de niveles)

//NotaPartitura y Partitura ahora estan en partitura.h

//Un ataque del enemigo que baja hacia el heroe
typedef struct Ataque
{
    TipoAtaque tipo;
    Vector2 inicio;
    Vector2 pos;
    float velocidad; //pixeles por segundo
    float t; //segundos desde que salio
    float espera; //segundos antes de salir
    int dano_medios;
    int activo; //0 = casilla libre
} Ataque;

//Un enemigo del mapa
typedef struct Enemigo
{
    const char *nombre;
    Vector3 pos;
    float tam;
    Color color;
    int vivo; //0 = ya lo vencimos
    const Partitura *partitura;
    TipoAtaque tipo_ataque;
    int es_tutorial; //1 = antes de pelear se muestra el tutorial
    int es_brujo; //1 = en el combate se ve la cara del brujo (el grafo)
} Enemigo;

//Una pantalla del tutorial
typedef struct PantallaTutorial
{
    const char *titulo;
    const char *linea1;
    const char *linea2;
} PantallaTutorial;




//Variables globales
static PilaEstados pila; //en que estado esta el juego

//Camara y heroe
static Camera3D camara;
static Heroe heroe;

//Niveles: lista ligada de nivel.c (las paredes de cada nivel estan en su nodo)
static Nivel *primer_nivel = NULL;
static Nivel *nivel_actual = NULL;
static int pocion_tomada[MAX_POCIONES]; //1 = ya se la tomo en este intento
static int palanca_jalada = 0;
static int juego_terminado = 0; //1 = vencio al ultimo enemigo y vio la cinematica final
static int cinematica_final = 0; //1 = la cinematica que se esta viendo es la del final
static float angulo_sol = 0.0f; //para el sol que gira en el patio
static Vector3 arboles_fondo[NUM_ARBOLES_FONDO]; //afuera del area de juego (solo se ven)
static int num_arboles_fondo = 0;

//Aviso en pantalla ("Se abrio la reja", "+1 corazon", etc.)
static const char *aviso_texto = NULL;
static float aviso_tiempo = 0.0f;

//Direcciones de la camara isometrica sobre el piso
static const Vector3 ADELANTE = {-0.7071f, 0.0f, -0.7071f};
static const Vector3 DERECHA  = {0.7071f, 0.0f, -0.7071f};

static const Vector3 DISTANCIA_CAMARA = {10.0f, 10.0f, 10.0f}; //distancia fija de la camara al heroe

//El enemigo del nivel actual (se llena con los datos del .txt)
static Enemigo enemigo_nivel;

static Enemigo *enemigo_actual = NULL; //contra quien estamos peleando

//Combate: cancion, tiempo y notas
static Music musica_combate;
static int musica_cargada = 0;
static int musica_pausada = 0;

static float tiempo_combate = 0.0f;
static int nota_actual = 0;

//Cuantas notas de cada tipo
static int perfectos = 0;
static int buenos = 0;
static int fallos = 0;

//Ultimo juicio (texto encima de la nota)
static const char *juicio_texto = NULL;
static Color juicio_color;
static Vector2 juicio_pos;
static float juicio_inicio = 0.0f;

//Tutorial
#define NUM_PANTALLAS_TUTORIAL 5
static const PantallaTutorial PANTALLAS_TUTORIAL[NUM_PANTALLAS_TUTORIAL] =
{
    {"Cada enemigo te reta a una cancion", "Si sobrevives hasta que termine, el enemigo cae", "La barra rosa te dice cuanto falta"},
    {"Pica los circulos", "Cuando el anillo toque el circulo, da clic encima", "Tambien puedes apuntar con el mouse y picar con Z o X"},
    {"Entre mas exacto, mejor", "Perfecto no te quita vida, bien te quita medio corazon", "y si fallas o lo dejas pasar pierdes un corazon completo"},
    {"Cuida tus corazones", "Tienes 5 corazones para toda la cancion", "Si se acaban antes de que termine, pierdes"},
    {"Listo?", "La cancion del tutorial es lenta y suena una campanita", "justo cuando hay que picar. Suerte!"}
};

static int pantalla_tutorial = 0;
static float tiempo_tutorial = 0.0f;
static Enemigo *enemigo_tutorial = NULL;
static int tutorial_visto = 0;

//Pantalla de resultado
static int resultado_gano = 0;
static int resultado_con_puntos = 0;
static const char *resultado_enemigo = NULL;
static float tiempo_resultado = 0.0f;

//Retratos del combate y sus caras (para las colisiones)
static const Rectangle MARCO_ENEMIGO = {40, 40, 320, 300};
static const Rectangle MARCO_HEROE = {90, 430, 220, 190};
static const Vector2 CARA_ENEMIGO = {200, 180};
static const float RADIO_CARA_ENEMIGO = 96.0f;
static const Vector2 CARA_HEROE = {200, 515};
static const float RADIO_CARA_HEROE = 60.0f;

//Ataques del enemigo (arreglo fijo, cada uno usa una casilla libre)
static Ataque ataques[MAX_ATAQUES];

//Espadazo del heroe
static float tiempo_tajo = -1.0f; //-1 = no hay espadazo
static int tajo_pego = 0;
static float marca_corte = 0.0f;

//Mascara del heroe (grafo de rostro.c)
static Rostro mascara_heroe;
static float tiempo_expresion = 0.0f;

//Cara del brujo (el mismo grafo con otra textura) y cuanto le dura su expresion
static Rostro cara_brujo;
static float tiempo_expresion_brujo = 0.0f;

//Sacudida de los retratos al recibir golpe
static float sacudida_enemigo = 0.0f;
static float sacudida_heroe = 0.0f;

//Area donde aparecen los circulos
static const Rectangle AREA_RITMO = {420, 40, 820, 640};

//Menu principal
#define NUM_OPCIONES 4
static const char *OPCIONES_MENU[NUM_OPCIONES] = {"Iniciar historia", "Jugar", "Modo libre", "Salir"};
static int opcion_menu = 0;

//Jugador y cronometro
static char nombre_jugador[MAX_NOMBRE_JUGADOR + 1] = "";
static int largo_nombre = 0;
static int nombre_con_cinematica = 0; //1 = despues del nombre va la cinematica de inicio
static int nombre_para_libre = 0; //1 = despues del nombre va el modo libre
static char clave_jugador[64] = ""; //solo mientras se escribe, despues se borra
static int largo_clave = 0;
static int campo_nombre = 0; //0 = usuario, 1 = contrasena
static int hay_puente = 0; //1 = existe puente.txt (se puede entrar con cuenta)
static int conectando = 0; //1 = en el siguiente frame se llama al puente
static char error_nombre[256] = "";
static char mensaje_subida[256] = ""; //si la partida se subio a la cuenta o no
static float tiempo_partida = 0.0f; //segundos jugados (mapa y combate)
static float tiempo_nivel = 0.0f; //segundos en el nivel actual
static const char *archivo_partida = NULL; //ruta del JSON guardado (para mostrarla en el resultado)
static int salir = 0; //1 = termina el ciclo principal


//Texturas del mapa (procedurales)
#define TEX_MAPA 64

static Texture2D tex_piedra;
static Texture2D tex_madera;
static Texture2D tex_pasto;
static Texture2D tex_losa;
static Texture2D tex_hojas;
static Texture2D tex_estandarte;
static Texture2D tex_alfombra;

//Ladrillos con mezcla oscura, cada fila corrida medio ladrillo
static Color pixel_piedra(int i, int j)
{
    int fila = i / 16;
    int x = (j + (fila % 2) * 16) % 32;
    if (i % 16 < 2 || x < 2) return (Color){60, 58, 55, 255};
    float k = 0.8f + 0.25f * ruido(i, j) + 0.15f * ruido(fila, (j + (fila % 2) * 16) / 32);
    return multiplicar_color((Color){150, 145, 135, 255}, k);
}

//Tablas de madera con vetas
static Color pixel_madera(int i, int j)
{
    if (j % 16 == 0) return (Color){60, 38, 20, 255};
    float veta = 0.85f + 0.15f * sinf(i * 0.4f + sinf(j * 0.7f) * 2.0f);
    return multiplicar_color((Color){150, 100, 55, 255}, veta * (0.9f + 0.15f * ruido(i, j)));
}

//Pasto con puntitos claros
static Color pixel_pasto(int i, int j)
{
    float r = ruido(i, j);
    float k = 0.85f + 0.2f * r;
    if (r > 0.93f) k = 1.3f;
    return multiplicar_color((Color){75, 125, 60, 255}, k);
}

//Losas de piedra del piso: cuadros grandes de 32 pixeles, cada uno con su tono
static Color pixel_losa(int i, int j)
{
    if (i % 32 < 2 || j % 32 < 2) return (Color){45, 43, 42, 255}; //la junta entre losas
    float k = 0.8f + 0.2f * ruido(i / 32, j / 32) + 0.12f * ruido(i, j);
    return multiplicar_color((Color){120, 118, 112, 255}, k);
}

//Hojas: verde con manchas claras y oscuras
static Color pixel_hojas(int i, int j)
{
    float k = 0.7f + 0.3f * ruido(i / 4, j / 4) + 0.15f * ruido(i, j);
    return multiplicar_color((Color){60, 120, 50, 255}, k);
}

//Estandarte: rojo con orilla dorada y un circulo dorado en medio
static Color pixel_estandarte(int i, int j)
{
    if (i < 4 || i > 59 || j < 4 || j > 59) return (Color){210, 170, 60, 255};
    float dx = j - 31.5f, dy = i - 28.0f;
    float d = sqrtf(dx * dx + dy * dy);
    if (d < 13.0f && d > 9.0f) return (Color){210, 170, 60, 255};
    if (d <= 9.0f) return (Color){110, 50, 150, 255}; //morado como la mascara
    return multiplicar_color((Color){150, 25, 30, 255}, 0.9f + 0.15f * ruido(i, j));
}

//Alfombra: roja con rombos dorados muy tenues
static Color pixel_alfombra(int i, int j)
{
    int x = abs(j - 32), y = abs(i - 32);
    float k = 0.9f + 0.1f * ruido(i, j);
    if (x + y == 20 || x + y == 21) return (Color){170, 120, 50, 255};
    return multiplicar_color((Color){130, 20, 28, 255}, k);
}

static void cargar_texturas_mapa(void)
{
    tex_piedra = generar_textura(TEX_MAPA, pixel_piedra);
    tex_madera = generar_textura(TEX_MAPA, pixel_madera);
    tex_pasto = generar_textura(TEX_MAPA, pixel_pasto);
    tex_losa = generar_textura(TEX_MAPA, pixel_losa);
    tex_hojas = generar_textura(TEX_MAPA, pixel_hojas);
    tex_estandarte = generar_textura(TEX_MAPA, pixel_estandarte);
    tex_alfombra = generar_textura(TEX_MAPA, pixel_alfombra);
}

static void descargar_texturas_mapa(void)
{
    UnloadTexture(tex_piedra);
    UnloadTexture(tex_madera);
    UnloadTexture(tex_pasto);
    UnloadTexture(tex_losa);
    UnloadTexture(tex_hojas);
    UnloadTexture(tex_estandarte);
    UnloadTexture(tex_alfombra);
}


//Colisiones
//Caja AABB a partir del centro y el tamaño
BoundingBox caja_de(Vector3 centro, Vector3 tam)
{
    BoundingBox caja;
    caja.min = (Vector3){centro.x - tam.x/2, centro.y - tam.y/2, centro.z - tam.z/2};
    caja.max = (Vector3){centro.x + tam.x/2, centro.y + tam.y/2, centro.z + tam.z/2};
    return caja;
}

//1 si el heroe en pos choca con alguna pared
int choca_con_paredes(Vector3 pos, float tam)
{
    BoundingBox caja_heroe = caja_de(pos, (Vector3){tam, tam, tam});

    for (int i = 0; i < nivel_actual->num_paredes; i++)
    {
        const Pared *p = &nivel_actual->paredes[i];
        if (!p->activa) continue; //la reja abierta ya no estorba
        BoundingBox caja_pared = caja_de(p->centro, p->tam);
        if (CheckCollisionBoxes(caja_heroe, caja_pared))
        {
            return 1;
        }
    }
    return 0;
}


//Empezar y terminar un combate
//Detiene la cancion y libera su memoria
void detener_musica(void)
{
    if (musica_cargada)
    {
        StopMusicStream(musica_combate);
        UnloadMusicStream(musica_combate);
        musica_cargada = 0;
    }
}

//Carga la cancion y la pone desde el inicio
void empezar_musica(const char *archivo)
{
    detener_musica();

    musica_combate = LoadMusicStream(archivo);
    musica_cargada = IsAudioDeviceReady() && IsMusicValid(musica_combate);
    musica_pausada = 0;

    //Si se pudo leer el archivo pero no hay bocinas, se libera de una vez (si no, se quedaba la memoria)
    if (!musica_cargada && IsMusicValid(musica_combate)) UnloadMusicStream(musica_combate);

    if (musica_cargada)
    {
        musica_combate.looping = false;
        PlayMusicStream(musica_combate);
    }
}

//Antes del primer combate se muestra el tutorial
void iniciar_tutorial(Enemigo *enemigo)
{
    enemigo_tutorial = enemigo;
    pantalla_tutorial = 0;
    tiempo_tutorial = 0.0f;
    pila_push(&pila, ESTADO_TUTORIAL);
}

//Reinicia todo el combate y mete COMBATE a la pila
void iniciar_combate(Enemigo *enemigo)
{
    enemigo_actual = enemigo;

    tiempo_combate = 0.0f;
    nota_actual = 0;
    perfectos = 0;
    buenos = 0;
    fallos = 0;
    juicio_texto = NULL;

    for (int i = 0; i < MAX_ATAQUES; i++) ataques[i].activo = 0;

    rostro_poner_expresion(&mascara_heroe, EXPRESION_SERIA);
    tiempo_expresion = 0.0f;
    rostro_dibujar_en_lienzo(&mascara_heroe, 0.0f);
    rostro_poner_expresion(&cara_brujo, EXPRESION_SERIA);
    tiempo_expresion_brujo = 0.0f;
    tiempo_tajo = -1.0f;
    marca_corte = 0.0f;
    sacudida_enemigo = 0.0f;
    sacudida_heroe = 0.0f;
    empezar_musica(enemigo->partitura->archivo_musica);

    pila_push(&pila, ESTADO_COMBATE);
}

//Mete la pantalla de resultado encima de la pila
void mostrar_resultado(int gano, int con_puntos)
{
    resultado_gano = gano;
    resultado_con_puntos = con_puntos;
    tiempo_resultado = 0.0f;
    pila_push(&pila, ESTADO_RESULTADO);
}

//Puntaje del combate (estas funciones las usan el resultado y el JSON)
//perfecto 300, bien 100, fallo 0
int calcular_puntaje(void)
{
    return perfectos * 300 + buenos * 100;
}

//Porcentaje del puntaje maximo
float calcular_precision(void)
{
    int total = perfectos + buenos + fallos;
    if (total == 0) return 0.0f;
    return (float)calcular_puntaje() / (float)(total * 300) * 100.0f;
}

//S, A, B, C o D
const char *calcular_calificacion(float precision)
{
    if (precision >= 95.0f) return "S";
    if (precision >= 90.0f) return "A";
    if (precision >= 80.0f) return "B";
    if (precision >= 70.0f) return "C";
    return "D";
}

//Guarda el resultado del nivel actual en la partida (para el JSON)
void guardar_resultado_nivel(int gano)
{
    ResultadoNivel r;
    snprintf(r.nivel_id, sizeof(r.nivel_id), "%s", nivel_actual->id);
    r.perfectos = perfectos;
    r.buenos = buenos;
    r.fallos = fallos;
    r.puntaje = calcular_puntaje();
    r.precision = calcular_precision();
    snprintf(r.calificacion, sizeof(r.calificacion), "%s", calcular_calificacion(r.precision));
    r.tiempo_seg = tiempo_nivel;
    r.completado = gano;
    partida_agregar_nivel(r);
}

//Con cuenta: el puente sube el JSON a la base de datos. Si falla, el JSON se queda en la compu
void subir_partida(void)
{
    if (!cuenta_activa())
    {
        snprintf(mensaje_subida, sizeof(mensaje_subida), "Invitado: la partida solo se guarda en esta compu");
    }
    else if (cuenta_subir_partida(archivo_partida))
    {
        snprintf(mensaje_subida, sizeof(mensaje_subida), "Subida a tu cuenta: %s", cuenta_mensaje());
    }
    else
    {
        snprintf(mensaje_subida, sizeof(mensaje_subida), "No se pudo subir (%s), subela despues en la pagina", cuenta_mensaje());
    }
}

//Termino la cancion y el heroe sigue vivo: el enemigo desaparece
void ganar_combate(void)
{
    detener_musica();
    guardar_resultado_nivel(1);
    archivo_partida = NULL;
    enemigo_actual->vivo = 0;
    resultado_enemigo = enemigo_actual->nombre;
    enemigo_actual = NULL;
    pila_pop(&pila);

    //Si era el ultimo nivel: despues del resultado va la cinematica final y luego el menu
    if (nivel_actual != NULL && nivel_actual->siguiente == NULL)
    {
        pila_vaciar(&pila);
        pila_push(&pila, ESTADO_MENU);
        pila_push(&pila, ESTADO_CINEMATICA);
        cinematica_final = 1;
        cinematica_empezar(1);
        archivo_partida = partida_exportar(1, tiempo_partida); //termino la historia: se guarda la partida
        subir_partida();
    }
    mostrar_resultado(1, 1);
}

//Se acabo la vida: regresa al menu
void perder_combate(void)
{
    detener_musica();
    guardar_resultado_nivel(0);
    archivo_partida = partida_exportar(0, tiempo_partida); //perdio: tambien se guarda (cuenta como derrota)
    subir_partida();
    resultado_enemigo = enemigo_actual->nombre;
    enemigo_actual = NULL;
    pila_vaciar(&pila);
    pila_push(&pila, ESTADO_MENU);
    mostrar_resultado(0, 1);
}


//Estado: EXPLORACION
//Muestra un aviso arriba de la pantalla por unos segundos
void avisar(const char *texto)
{
    aviso_texto = texto;
    aviso_tiempo = DURACION_AVISO;
}

//Entra al nivel n: el heroe en su inicio, el enemigo con los datos del .txt, pociones, reja y antorcha
void entrar_nivel(Nivel *n)
{
    nivel_actual = n;
    tiempo_nivel = 0.0f;
    heroe.pos = n->pos_heroe;
    caballero_reiniciar(&heroe.anim);

    enemigo_nivel.nombre = n->enemigo;
    enemigo_nivel.pos = n->pos_enemigo;
    enemigo_nivel.tam = n->tam_enemigo;
    enemigo_nivel.color = n->color_enemigo;
    enemigo_nivel.vivo = 1;
    enemigo_nivel.partitura = partitura_de(n->cancion);
    enemigo_nivel.es_tutorial = n->es_tutorial;
    enemigo_nivel.es_brujo = n->es_brujo;
    enemigo_nivel.tipo_ataque = n->ataque;

    for (int i = 0; i < MAX_POCIONES; i++) pocion_tomada[i] = 0;
    palanca_jalada = 0;
    for (int i = 0; i < n->num_paredes; i++)
    {
        TipoPared t = n->paredes[i].tipo;
        if (t == PARED_REJA || t == PARED_PUERTA) n->paredes[i].activa = 1; //reja y puerta vuelven a estar cerradas
    }

    //Luz: afuera sol fuerte, adentro poca luz y las antorchas de los muros
    luz_poner_ambiente(n->interior ? LUZ_AMBIENTE_INTERIOR : LUZ_AMBIENTE);
    luz_poner_sol(n->sol, SOL_COLOR, n->interior ? SOL_INTENSIDAD_INTERIOR : SOL_INTENSIDAD);
    luz_quitar_antorchas();
    for (int i = 0; i < n->num_antorchas; i++)
    {
        EnMuro a = n->antorchas[i];
        Vector3 p = {a.pos.x + a.dir.x * 0.3f, a.pos.y + 0.1f, a.pos.z + a.dir.z * 0.3f}; //la luz un poco hacia el cuarto
        luz_agregar_antorcha(p, ANTORCHA_COLOR, ANTORCHA_INTENSIDAD, ANTORCHA_ALCANCE);
    }

    //Afuera: arboles de adorno alrededor del area de juego, en lugares "al azar" (siempre los mismos por el ruido)
    num_arboles_fondo = 0;
    for (int k = 0; !n->interior && k < 400 && num_arboles_fondo < NUM_ARBOLES_FONDO; k++)
    {
        float x = (ruido(k, 11) - 0.5f) * (n->ancho + 2 * MARGEN_FONDO - 4);
        float z = (ruido(k, 23) - 0.5f) * (n->largo + 2 * MARGEN_FONDO - 4);
        int fuera = fabsf(x) > n->ancho / 2.0f + 1.5f || z > n->largo / 2.0f + 1.0f; //no adentro del castillo
        if (fuera) arboles_fondo[num_arboles_fondo++] = (Vector3){x, 0.0f, z};
    }

    camara.target = (Vector3){heroe.pos.x, 0.0f, heroe.pos.z};
    camara.position = (Vector3){camara.target.x + DISTANCIA_CAMARA.x, DISTANCIA_CAMARA.y, camara.target.z + DISTANCIA_CAMARA.z};
    aviso_tiempo = 0.0f;
}

//Partida nueva: vida llena y desde el primer nivel
void reiniciar_mundo(void)
{
    heroe.tam = 0.7f;
    heroe.velocidad = 5.0f;
    heroe.vida_medios = VIDA_MAX_MEDIOS;
    tutorial_visto = 0;
    juego_terminado = 0;
    tiempo_partida = 0.0f;
    partida_iniciar(nombre_jugador);

    camara.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camara.fovy = 14.0f;
    camara.projection = CAMERA_ORTHOGRAPHIC;

    if (primer_nivel != NULL) entrar_nivel(primer_nivel);
}

//1 si el heroe toca un objeto en p (solo cuenta x y z, como si fuera un circulo en el piso)
int toca(Vector3 p, float radio)
{
    float dx = heroe.pos.x - p.x, dz = heroe.pos.z - p.z;
    float r = radio + heroe.tam / 2;
    return dx * dx + dz * dz < r * r;
}

//Pociones, palanca y salida. Regresa 1 si el heroe cambio de nivel o termino el juego
int revisar_objetos(void)
{
    for (int i = 0; i < nivel_actual->num_pociones; i++)
    {
        if (!pocion_tomada[i] && toca(nivel_actual->pociones[i], 0.3f) && heroe.vida_medios < VIDA_MAX_MEDIOS)
        {
            pocion_tomada[i] = 1;
            heroe.vida_medios += CURA_POCION;
            if (heroe.vida_medios > VIDA_MAX_MEDIOS) heroe.vida_medios = VIDA_MAX_MEDIOS;
            avisar("+1 corazon");
        }
    }

    if (nivel_actual->tiene_palanca && !palanca_jalada && toca(nivel_actual->pos_palanca, 0.3f))
    {
        palanca_jalada = 1;
        for (int i = 0; i < nivel_actual->num_paredes; i++)
        {
            if (nivel_actual->paredes[i].tipo == PARED_REJA) nivel_actual->paredes[i].activa = 0;
        }
        avisar("Se abrio la reja");
    }

    //Al vencer al enemigo se abre la puerta
    if (!enemigo_nivel.vivo)
    {
        for (int i = 0; i < nivel_actual->num_paredes; i++)
        {
            if (nivel_actual->paredes[i].tipo == PARED_PUERTA) nivel_actual->paredes[i].activa = 0;
        }
    }

    if (nivel_actual->tiene_salida && toca(nivel_actual->pos_salida, 0.6f))
    {
        if (enemigo_nivel.vivo)
        {
            if (aviso_tiempo <= 0.0f) avisar("La salida se abre al vencer al enemigo");
        }
        else if (nivel_actual->siguiente != NULL)
        {
            entrar_nivel(nivel_actual->siguiente); //avanzar en la lista ligada
            return 1;
        }
        else
        {
            juego_terminado = 1; //era el ultimo nivel
            pila_vaciar(&pila);
            pila_push(&pila, ESTADO_MENU);
            return 1;
        }
    }
    return 0;
}

//Movimiento del heroe, colisiones y camara
void actualizar_exploracion(float dt)
{
    //Teclas de prueba: K quita y L da medio corazon
    if (IsKeyPressed(KEY_K))
    {
        heroe.vida_medios--;
    }
    if (IsKeyPressed(KEY_L) && heroe.vida_medios < VIDA_MAX_MEDIOS)
    {
        heroe.vida_medios++;
    }

    if (heroe.vida_medios <= 0)
    {
        pila_vaciar(&pila);
        pila_push(&pila, ESTADO_MENU);
        mostrar_resultado(0, 0);
        return;
    }

    //El cronometro solo avanza jugando (en pausa, tutorial y resultado no se llama esta funcion)
    tiempo_partida += dt;
    tiempo_nivel += dt;

    if (IsKeyPressed(KEY_P))
    {
        pila_push(&pila, ESTADO_PAUSA);
        return;
    }

    //Teclado a direccion del mundo (la camara esta en diagonal)
    float en_x = 0.0f;
    float en_y = 0.0f;
    if (IsKeyDown(KEY_D)) en_x += 1.0f;
    if (IsKeyDown(KEY_A)) en_x -= 1.0f;
    if (IsKeyDown(KEY_W)) en_y += 1.0f;
    if (IsKeyDown(KEY_S)) en_y -= 1.0f;

    float mov_x = DERECHA.x * en_x + ADELANTE.x * en_y;
    float mov_z = DERECHA.z * en_x + ADELANTE.z * en_y;

    float largo = sqrtf(mov_x * mov_x + mov_z * mov_z);
    if (largo > 0.0f)
    {
        mov_x /= largo;
        mov_z /= largo;
    }

    //Las antorchas parpadean y el sol del patio gira
    luz_parpadear_antorchas((float)GetTime());

    //El sol del patio da vueltas en circulo (x = coseno, z = seno) a la misma altura
    if (nivel_actual->sol_gira)
    {
        angulo_sol += SOL_VELOCIDAD * dt;
        luz_poner_sol((Vector3){cosf(angulo_sol), SOL_ALTURA, sinf(angulo_sol)}, SOL_COLOR, SOL_INTENSIDAD);
    }

    if (aviso_tiempo > 0.0f) aviso_tiempo -= dt;

    //Animacion del caballero y mascara seria en el mapa
    caballero_animar(&heroe.anim, mov_x, mov_z, dt);

    if (mascara_heroe.expresion != EXPRESION_SERIA) rostro_poner_expresion(&mascara_heroe, EXPRESION_SERIA);
    rostro_actualizar(&mascara_heroe, dt);

    //Un eje a la vez para poder deslizarse por las paredes
    Vector3 nueva = heroe.pos;

    nueva.x += mov_x * heroe.velocidad * dt;
    if (choca_con_paredes(nueva, heroe.tam))
    {
        nueva.x = heroe.pos.x;
    }

    nueva.z += mov_z * heroe.velocidad * dt;
    if (choca_con_paredes(nueva, heroe.tam))
    {
        nueva.z = heroe.pos.z;
    }

    heroe.pos = nueva;

    //No salir del mapa
    float limite_x = nivel_actual->ancho / 2.0f - heroe.tam / 2;
    float limite_z = nivel_actual->largo / 2.0f - heroe.tam / 2;
    if (heroe.pos.x >  limite_x) heroe.pos.x =  limite_x;
    if (heroe.pos.x < -limite_x) heroe.pos.x = -limite_x;
    if (heroe.pos.z >  limite_z) heroe.pos.z =  limite_z;
    if (heroe.pos.z < -limite_z) heroe.pos.z = -limite_z;

    //Pociones, palanca y salida (si cambia de nivel ya no sigue este frame)
    if (revisar_objetos()) return;

    //Tocar al enemigo empieza el combate (o el tutorial)
    if (enemigo_nivel.vivo)
    {
        BoundingBox caja_heroe = caja_de(heroe.pos, (Vector3){heroe.tam, heroe.tam, heroe.tam});
        BoundingBox caja_enemigo = caja_de(enemigo_nivel.pos, (Vector3){enemigo_nivel.tam, enemigo_nivel.tam, enemigo_nivel.tam});
        if (CheckCollisionBoxes(caja_heroe, caja_enemigo))
        {
            if (enemigo_nivel.es_tutorial && !tutorial_visto)
            {
                iniciar_tutorial(&enemigo_nivel);
            }
            else
            {
                iniciar_combate(&enemigo_nivel);
            }
            return;
        }
    }

    //La camara sigue al heroe con retraso (lerp)
    float t = 5.0f * dt;
    if (t > 1.0f) t = 1.0f;
    camara.target.x += (heroe.pos.x - camara.target.x) * t;
    camara.target.z += (heroe.pos.z - camara.target.z) * t;
    camara.position.x = camara.target.x + DISTANCIA_CAMARA.x;
    camara.position.y = camara.target.y + DISTANCIA_CAMARA.y;
    camara.position.z = camara.target.z + DISTANCIA_CAMARA.z;
}


//Antorcha en el muro: soporte de fierro y la flama (la flama no usa luz porque ella es la luz)
void dibujar_antorcha(const EnMuro *a)
{
    Color fierro = {60, 60, 66, 255};
    rlPushMatrix();
        rlTranslatef(a->pos.x, a->pos.y, a->pos.z);
        rlRotatef(atan2f(a->dir.x, a->dir.z) * RAD2DEG, 0, 1, 0); //+z local apunta hacia el cuarto
        luz_caja((Vector3){0, -0.12f, -0.06f}, (Vector3){0.06f, 0.06f, 0.14f}, (Texture2D){0}, fierro, MAT_ACERO);
        luz_caja((Vector3){0, -0.18f, 0}, (Vector3){0.05f, 0.18f, 0.05f}, (Texture2D){0}, fierro, MAT_ACERO);
        luz_caja((Vector3){0, -0.04f, 0}, (Vector3){0.14f, 0.08f, 0.14f}, (Texture2D){0}, fierro, MAT_ACERO);
    rlPopMatrix();

    float t = (float)GetTime();
    float tam = 1.0f + 0.12f * sinf(t * 11.0f + a->pos.x);
    DrawSphere((Vector3){a->pos.x, a->pos.y + 0.05f, a->pos.z}, 0.12f * tam, (Color){255, 120, 30, 255});
    DrawSphere((Vector3){a->pos.x, a->pos.y + 0.11f, a->pos.z}, 0.07f * tam, (Color){255, 220, 90, 255});
}
//Reja de barrotes de fierro (solo se dibuja si esta cerrada)
void dibujar_reja(const Pared *p)
{
    if (!p->activa) return;
    Color fierro = {90, 90, 100, 255};
    for (int i = 0; i < 5; i++)
    {
        float x = p->centro.x - p->tam.x / 2 + p->tam.x * (i + 0.5f) / 5;
        luz_caja((Vector3){x, p->centro.y, p->centro.z}, (Vector3){0.08f, p->tam.y, 0.08f}, (Texture2D){0}, fierro, MAT_ACERO);
    }
    luz_caja((Vector3){p->centro.x, p->centro.y + p->tam.y / 2 - 0.1f, p->centro.z}, (Vector3){p->tam.x, 0.08f, 0.1f}, (Texture2D){0}, fierro, MAT_ACERO);
    luz_caja((Vector3){p->centro.x, p->centro.y - p->tam.y / 4, p->centro.z}, (Vector3){p->tam.x, 0.08f, 0.1f}, (Texture2D){0}, fierro, MAT_ACERO);
}

//Pocion roja que flota y sube y baja
void dibujar_pocion(Vector3 p)
{
    float y = 0.35f + 0.06f * sinf((float)GetTime() * 3.0f + p.x);
    luz_esfera((Vector3){p.x, y, p.z}, (Vector3){0.17f, 0.17f, 0.17f}, (Texture2D){0}, (Color){200, 30, 60, 255}, MAT_MASCARA);
    luz_caja((Vector3){p.x, y + 0.2f, p.z}, (Vector3){0.07f, 0.12f, 0.07f}, (Texture2D){0}, (Color){200, 210, 220, 255}, MAT_ACERO);
    luz_caja((Vector3){p.x, y + 0.29f, p.z}, (Vector3){0.09f, 0.06f, 0.09f}, tex_madera, WHITE, MAT_CUERO);
}

//Palanca: la base y el palo, que se inclina al otro lado cuando ya se jalo
void dibujar_palanca(Vector3 p)
{
    luz_caja((Vector3){p.x, 0.08f, p.z}, (Vector3){0.45f, 0.16f, 0.3f}, tex_piedra, WHITE, MAT_PIEDRA);
    rlPushMatrix();
        rlTranslatef(p.x, 0.16f, p.z);
        rlRotatef(palanca_jalada ? -35.0f : 35.0f, 0, 0, 1);
        luz_caja((Vector3){0, 0.25f, 0}, (Vector3){0.06f, 0.5f, 0.06f}, tex_madera, WHITE, MAT_CUERO);
        luz_esfera((Vector3){0, 0.52f, 0}, (Vector3){0.07f, 0.07f, 0.07f}, (Texture2D){0}, (Color){200, 40, 40, 255}, MAT_MASCARA);
    rlPopMatrix();
}

//Puerta de madera: cerrada tapa la celda, abierta se ve girada hacia el cuarto y atras un hueco oscuro
void dibujar_puerta(const Pared *p, Vector3 dir)
{
    rlPushMatrix();
        rlTranslatef(p->centro.x, 0.0f, p->centro.z);
        rlRotatef(atan2f(dir.x, dir.z) * RAD2DEG, 0, 1, 0); //+z local apunta hacia el piso libre
        if (p->activa)
        {
            luz_caja((Vector3){0, p->tam.y / 2, 0}, (Vector3){1.0f, p->tam.y, 0.25f}, tex_madera, WHITE, MAT_CUERO);
            luz_caja((Vector3){0, 0.5f, 0.14f}, (Vector3){1.0f, 0.08f, 0.03f}, (Texture2D){0}, (Color){60, 60, 66, 255}, MAT_ACERO);
            luz_caja((Vector3){0, 1.6f, 0.14f}, (Vector3){1.0f, 0.08f, 0.03f}, (Texture2D){0}, (Color){60, 60, 66, 255}, MAT_ACERO);
        }
        else
        {
            luz_caja((Vector3){0, p->tam.y / 2, -0.3f}, (Vector3){0.95f, p->tam.y, 0.1f}, (Texture2D){0}, (Color){15, 12, 12, 255}, MAT_TELA);
            luz_caja((Vector3){-0.45f, p->tam.y / 2, 0.5f}, (Vector3){0.1f, p->tam.y, 1.0f}, tex_madera, WHITE, MAT_CUERO);
        }
    rlPopMatrix();
}

//Escalera: 5 escalones que suben hacia el muro (al lado contrario del piso libre)
void dibujar_escalera(Vector3 pos, Vector3 dir)
{
    rlPushMatrix();
        rlTranslatef(pos.x, 0.0f, pos.z);
        rlRotatef(atan2f(dir.x, dir.z) * RAD2DEG, 0, 1, 0);
        for (int k = 0; k < 5; k++)
        {
            float alto = 0.2f * (k + 1);
            luz_caja((Vector3){0, alto / 2, 0.4f - k * 0.2f}, (Vector3){0.95f, alto, 0.2f}, tex_piedra, WHITE, MAT_PIEDRA);
        }
    rlPopMatrix();
}

//Maceta de piedra con un arbusto
void dibujar_maceta(Vector3 p)
{
    luz_cilindro((Vector3){p.x, 0.0f, p.z}, 0.28f, 0.36f, 0.45f, tex_losa, WHITE, MAT_PIEDRA);
    luz_cilindro((Vector3){p.x, 0.45f, p.z}, 0.4f, 0.4f, 0.08f, tex_losa, WHITE, MAT_PIEDRA); //la orilla
    luz_esfera((Vector3){p.x, 0.72f, p.z}, (Vector3){0.36f, 0.3f, 0.36f}, tex_hojas, WHITE, MAT_TELA);
}
//Arbol: tronco y tres esferas de hojas
void dibujar_arbol(Vector3 p)
{
    luz_cilindro((Vector3){p.x, 0.0f, p.z}, 0.15f, 0.1f, 1.2f, tex_madera, (Color){150, 120, 100, 255}, MAT_CUERO);
    luz_esfera((Vector3){p.x, 1.45f, p.z}, (Vector3){0.65f, 0.5f, 0.65f}, tex_hojas, WHITE, MAT_TELA);
    luz_esfera((Vector3){p.x + 0.15f, 1.9f, p.z - 0.1f}, (Vector3){0.45f, 0.4f, 0.45f}, tex_hojas, WHITE, MAT_TELA);
    luz_esfera((Vector3){p.x - 0.25f, 1.65f, p.z + 0.2f}, (Vector3){0.35f, 0.3f, 0.35f}, tex_hojas, WHITE, MAT_TELA);
}

//Columna: base, el cuerpo redondo y el capitel
void dibujar_columna(const Pared *p)
{
    float alto = p->tam.y;
    luz_caja((Vector3){p->centro.x, 0.08f, p->centro.z}, (Vector3){0.8f, 0.16f, 0.8f}, tex_losa, WHITE, MAT_PIEDRA);
    luz_cilindro((Vector3){p->centro.x, 0.16f, p->centro.z}, 0.28f, 0.26f, alto - 0.32f, tex_losa, WHITE, MAT_PIEDRA);
    luz_caja((Vector3){p->centro.x, alto - 0.08f, p->centro.z}, (Vector3){0.8f, 0.16f, 0.8f}, tex_losa, WHITE, MAT_PIEDRA);
}

//Torre de esquina: cuadrada, mas ancha y alta que los muros, con almenas en los 4 lados
void dibujar_torre(Vector3 centro, float alto)
{
    float lado = 1.8f;
    luz_caja((Vector3){centro.x, alto / 2, centro.z}, (Vector3){lado, alto, lado}, tex_piedra, WHITE, MAT_PIEDRA);
    for (int k = 0; k < 3; k++)
    {
        float d = -lado / 2 + 0.25f + k * (lado - 0.5f) / 2; //3 almenas por lado
        luz_caja((Vector3){centro.x + d, alto + 0.22f, centro.z - lado / 2 + 0.2f}, (Vector3){0.5f, 0.45f, 0.4f}, tex_piedra, WHITE, MAT_PIEDRA);
        luz_caja((Vector3){centro.x + d, alto + 0.22f, centro.z + lado / 2 - 0.2f}, (Vector3){0.5f, 0.45f, 0.4f}, tex_piedra, WHITE, MAT_PIEDRA);
        luz_caja((Vector3){centro.x - lado / 2 + 0.2f, alto + 0.22f, centro.z + d}, (Vector3){0.4f, 0.45f, 0.5f}, tex_piedra, WHITE, MAT_PIEDRA);
        luz_caja((Vector3){centro.x + lado / 2 - 0.2f, alto + 0.22f, centro.z + d}, (Vector3){0.4f, 0.45f, 0.5f}, tex_piedra, WHITE, MAT_PIEDRA);
    }
}
//Almenas: los cuadros de arriba de un muro alto (uno si y uno no), a lo largo de su lado mas largo
void dibujar_almenas(Vector3 centro, Vector3 tam)
{
    float arriba = centro.y + tam.y / 2;
    int en_x = tam.x >= tam.z;
    float largo = en_x ? tam.x : tam.z;
    float inicio = en_x ? centro.x - tam.x / 2 : centro.z - tam.z / 2;
    for (float d = inicio; d + 0.5f <= inicio + largo + 0.01f; d += 1.0f)
    {
        if (en_x) luz_caja((Vector3){d + 0.25f, arriba + 0.22f, centro.z}, (Vector3){0.5f, 0.45f, tam.z}, tex_piedra, WHITE, MAT_PIEDRA);
        else luz_caja((Vector3){centro.x, arriba + 0.22f, d + 0.25f}, (Vector3){tam.x, 0.45f, 0.5f}, tex_piedra, WHITE, MAT_PIEDRA);
    }
}
//Estandarte colgado del muro; se mece poquito
void dibujar_estandarte(const EnMuro *e)
{
    float meneo = sinf((float)GetTime() * 1.5f + e->pos.x) * 3.0f;
    rlPushMatrix();
        rlTranslatef(e->pos.x, e->pos.y, e->pos.z);
        rlRotatef(atan2f(e->dir.x, e->dir.z) * RAD2DEG, 0, 1, 0);
        luz_caja((Vector3){0, 0, 0}, (Vector3){0.8f, 0.05f, 0.05f}, (Texture2D){0}, (Color){60, 60, 66, 255}, MAT_ACERO); //el palo
        rlRotatef(meneo, 1, 0, 0);
        luz_caja((Vector3){0, -0.7f, 0.02f}, (Vector3){0.65f, 1.3f, 0.03f}, tex_estandarte, WHITE, MAT_TELA);
    rlPopMatrix();
}

//El castillo detras de la fachada: un bloque de piedra con muros a los lados y torres atras,
//para que del otro lado de la puerta no se vea pasto
void dibujar_castillo(const Nivel *n)
{
    float fondo = PROFUNDIDAD_CASTILLO;
    float frente = -n->largo / 2.0f; //la orilla de atras de la fila de la fachada
    float izq = -n->ancho / 2.0f, der = n->ancho / 2.0f;
    float zc = frente - fondo / 2;

    //El cuerpo del castillo y su techo de losas (un poco abajo de la fachada para que asomen las almenas)
    luz_caja_baldosa((Vector3){0, ALTO_CASTILLO / 2, zc}, (Vector3){(float)n->ancho, ALTO_CASTILLO, fondo}, tex_piedra, WHITE, MAT_PIEDRA, 2.0f);
    luz_caja_baldosa((Vector3){0, ALTO_CASTILLO + 0.05f, zc}, (Vector3){n->ancho - 2.0f, 0.1f, fondo - 2.0f}, tex_losa, WHITE, MAT_PIEDRA, 2.0f);

    //Muros de los lados y de atras, a la altura de la fachada, con almenas
    Vector3 muros[3][2] = {
        {{izq + 0.5f, 2.0f, zc}, {1.0f, 4.0f, fondo}},
        {{der - 0.5f, 2.0f, zc}, {1.0f, 4.0f, fondo}},
        {{0.0f, 2.0f, frente - fondo + 0.5f}, {(float)n->ancho, 4.0f, 1.0f}}
    };
    for (int i = 0; i < 3; i++)
    {
        luz_caja_baldosa(muros[i][0], muros[i][1], tex_piedra, WHITE, MAT_PIEDRA, 1.0f);
        dibujar_almenas(muros[i][0], muros[i][1]);
    }

    //Torres en las esquinas de atras
    dibujar_torre((Vector3){izq + 0.5f, 0, frente - fondo + 0.5f}, 5.5f);
    dibujar_torre((Vector3){der - 0.5f, 0, frente - fondo + 0.5f}, 5.5f);
}

//El fondo detras del nivel: cielo y pasto alrededor afuera; adentro el resto del castillo (muros a la altura de arriba)
void dibujar_fondo_3d(const Nivel *n)
{
    float ancho = n->ancho + 2 * MARGEN_FONDO, largo = n->largo + 2 * MARGEN_FONDO;
    if (n->interior) ancho = n->ancho + 2 * MARGEN_FONDO_INTERIOR;
    if (!n->interior)
    {
        luz_caja_baldosa((Vector3){0.0f, -0.05f, 0.0f}, (Vector3){ancho, 0.1f, largo}, tex_pasto, WHITE, MAT_PASTO, 2.0f);
        for (int i = 0; i < num_arboles_fondo; i++) dibujar_arbol(arboles_fondo[i]);
        if (n->tiene_castillo) dibujar_castillo(n);
        return;
    }

    //Adentro: 4 bloques de muro alrededor del nivel, como si el castillo siguiera
    Color oscuro = {120, 115, 110, 255};
    float m = MARGEN_FONDO_INTERIOR, a = 1.5f;
    luz_caja_baldosa((Vector3){0, a / 2, -n->largo / 2.0f - m / 2}, (Vector3){ancho, a, m}, tex_piedra, oscuro, MAT_PIEDRA, 2.0f);
    luz_caja_baldosa((Vector3){0, a / 2,  n->largo / 2.0f + m / 2}, (Vector3){ancho, a, m}, tex_piedra, oscuro, MAT_PIEDRA, 2.0f);
    luz_caja_baldosa((Vector3){-n->ancho / 2.0f - m / 2, a / 2, 0}, (Vector3){m, a, (float)n->largo}, tex_piedra, oscuro, MAT_PIEDRA, 2.0f);
    luz_caja_baldosa((Vector3){ n->ancho / 2.0f + m / 2, a / 2, 0}, (Vector3){m, a, (float)n->largo}, tex_piedra, oscuro, MAT_PIEDRA, 2.0f);
}


//HUD
//Corazon con dos circulos y un triangulo
void dibujar_corazon(float x, float y, float tam, Color color)
{
    float r = tam / 4.0f;

    DrawCircle((int)(x + r), (int)(y + r), r, color);
    DrawCircle((int)(x + 3 * r), (int)(y + r), r, color);

    DrawTriangle((Vector2){x, y + r * 1.3f}, (Vector2){x + tam / 2, y + tam}, (Vector2){x + tam, y + r * 1.3f}, color);
}

//Un corazon lleno, a la mitad o vacio
void dibujar_corazon_vida(float x, float y, float tam, int medios_de_este)
{
    const Color ROJO = {220, 40, 50, 255};
    const Color VACIO = {70, 70, 80, 255};

    dibujar_corazon(x, y, tam, VACIO);

    if (medios_de_este >= 2)
    {
        dibujar_corazon(x, y, tam, ROJO);
    }
    else if (medios_de_este == 1)
    {
        BeginScissorMode((int)x, (int)y, (int)(tam / 2), (int)tam);
            dibujar_corazon(x, y, tam, ROJO);
        EndScissorMode();
    }
}

//Los 5 corazones
void dibujar_vidas(float x0, float y0, int medios)
{
    const float tam = 36.0f;

    for (int i = 0; i < VIDA_MAX_MEDIOS / 2; i++)
    {
        float x = x0 + i * (tam + 8);
        dibujar_corazon_vida(x, y0, tam, medios - i * 2);
    }
}

//Los corazones con la vida del heroe
void dibujar_hud(float x0, float y0)
{
    dibujar_vidas(x0, y0, heroe.vida_medios);
}

//Nombre del jugador y el cronometro (mm:ss) arriba a la derecha
void dibujar_cronometro(void)
{
    int minutos = (int)tiempo_partida / 60;
    int segundos = (int)tiempo_partida % 60;
    const char *texto = TextFormat("%s%s   %02d:%02d", nombre_jugador, cuenta_activa() ? "" : " (invitado)", minutos, segundos);
    texto_dibujar(texto, ANCHO_VENTANA - texto_medir(texto, 20) - 110, 12, 20, RAYWHITE); //a la izquierda de los FPS
}

//Dibuja el mapa: piso, paredes, objetos, heroe y enemigo
void dibujar_exploracion(void)
{
    Nivel *n = nivel_actual;

    //Cielo afuera, oscuridad morada adentro (degradado de arriba hacia abajo)
    if (n->interior) DrawRectangleGradientV(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){28, 22, 38, 255}, (Color){8, 6, 12, 255});
    else DrawRectangleGradientV(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){120, 175, 230, 255}, (Color){215, 230, 240, 255});

    BeginMode3D(camara);

        dibujar_fondo_3d(n);

        //El piso segun el nivel: pasto afuera, losas o madera adentro
        Vector3 tam_piso = {(float)n->ancho, 0.1f, (float)n->largo};
        if (n->piso == PISO_PIEDRA) luz_caja((Vector3){0.0f, -0.05f, 0.0f}, tam_piso, tex_losa, WHITE, MAT_PIEDRA);
        else if (n->piso == PISO_MADERA) luz_caja((Vector3){0.0f, -0.05f, 0.0f}, tam_piso, tex_madera, (Color){200, 185, 170, 255}, MAT_CUERO);
        else if (n->interior) luz_caja((Vector3){0.0f, -0.05f, 0.0f}, tam_piso, tex_pasto, WHITE, MAT_PASTO); //afuera el pasto ya lo puso el fondo

        for (int i = 0; i < n->num_alfombra; i++)
        {
            Vector3 c = n->alfombra[i];
            luz_caja((Vector3){c.x, 0.01f, c.z}, (Vector3){1.0f, 0.02f, 1.0f}, tex_alfombra, WHITE, MAT_TELA);
        }

        for (int i = 0; i < n->num_paredes; i++)
        {
            const Pared *p = &n->paredes[i];
            if (p->tipo == PARED_REJA) dibujar_reja(p);
            else if (p->tipo == PARED_PUERTA) dibujar_puerta(p, n->dir_salida);
            else if (p->tipo == PARED_MACETA) dibujar_maceta(p->centro);
            else if (p->tipo == PARED_ARBOL) dibujar_arbol((Vector3){p->centro.x, 0.0f, p->centro.z});
            else if (p->tipo == PARED_COLUMNA) dibujar_columna(p);
            else if (p->tipo == PARED_TORRE) dibujar_torre(p->centro, p->tam.y);
            else if (p->tipo == PARED_MADERA) luz_caja(p->centro, p->tam, tex_madera, p->color, MAT_CUERO);
            else
            {
                luz_caja(p->centro, p->tam, tex_piedra, p->color, MAT_PIEDRA);
                if (p->centro.y + p->tam.y / 2 > 3.0f) dibujar_almenas(p->centro, p->tam); //solo los muros altos de la torre
            }
        }

        for (int i = 0; i < n->num_antorchas; i++) dibujar_antorcha(&n->antorchas[i]);
        for (int i = 0; i < n->num_estandartes; i++) dibujar_estandarte(&n->estandartes[i]);
        if (n->tiene_salida && n->salida == SALIDA_ESCALERA) dibujar_escalera(n->pos_salida, n->dir_salida);
        if (n->tiene_palanca) dibujar_palanca(n->pos_palanca);
        for (int i = 0; i < n->num_pociones; i++)
        {
            if (!pocion_tomada[i]) dibujar_pocion(n->pociones[i]);
        }

        caballero_dibujar(&heroe.anim, (Vector3){heroe.pos.x, 0.0f, heroe.pos.z}, &mascara_heroe);

        if (enemigo_nivel.vivo)
        {
            float t = enemigo_nivel.tam;
            luz_caja(enemigo_nivel.pos, (Vector3){t, t, t}, (Texture2D){0}, enemigo_nivel.color, MAT_ACERO);
        }

    EndMode3D();

    texto_dibujar("WASD: moverse   P: pausa", 10, 10, 20, RAYWHITE);
    texto_dibujar(n->nombre, ANCHO_VENTANA / 2 - texto_medir(n->nombre, 24) / 2, 12, 24, (Color){255, 220, 150, 255});

    //El aviso se desvanece en el ultimo segundo
    if (aviso_tiempo > 0.0f && aviso_texto != NULL)
    {
        float alfa = aviso_tiempo < 1.0f ? aviso_tiempo : 1.0f;
        int ancho = texto_medir(aviso_texto, 28);
        DrawRectangle(ANCHO_VENTANA / 2 - ancho / 2 - 16, 60, ancho + 32, 44, Fade(BLACK, 0.6f * alfa));
        texto_dibujar(aviso_texto, ANCHO_VENTANA / 2 - ancho / 2, 68, 28, Fade(RAYWHITE, alfa));
    }

    dibujar_hud(20.0f, 45.0f);
    dibujar_cronometro();
}


//Estado: COMBATE
//Cuantas notas tiene la partitura del enemigo
int total_notas(void)
{
    return enemigo_actual->partitura->num_notas;
}

//La nota n
const NotaPartitura *nota_de(int n)
{
    return &enemigo_actual->partitura->notas[n];
}

//Segundo de la cancion de la nota n (desfase + beat * 60 / bpm)
float tiempo_de_nota(int n)
{
    const Partitura *p = enemigo_actual->partitura;
    return p->desfase + nota_de(n)->beat * (60.0f / p->bpm);
}

//Cambia la expresion de la mascara por un rato
void cambiar_expresion_heroe(Expresion e, float duracion)
{
    rostro_poner_expresion(&mascara_heroe, e);
    tiempo_expresion = duracion;
}

//Lo mismo para la cara del brujo (solo si el enemigo es el brujo)
void cambiar_expresion_brujo(Expresion e, float duracion)
{
    if (enemigo_actual == NULL || !enemigo_actual->es_brujo) return;
    rostro_poner_expresion(&cara_brujo, e);
    tiempo_expresion_brujo = duracion;
}

//Cuanto sube el retrato del heroe en la embestida
float desplazamiento_heroe(void)
{
    if (tiempo_tajo < 0.0f) return 0.0f;

    if (tiempo_tajo < TAJO_SUBIDA)
    {
        return -TAJO_ALTURA * (tiempo_tajo / TAJO_SUBIDA);
    }
    if (tiempo_tajo < TAJO_SUBIDA + TAJO_CORTE)
    {
        return -TAJO_ALTURA;
    }
    float t = (tiempo_tajo - TAJO_SUBIDA - TAJO_CORTE) / TAJO_REGRESO;
    if (t > 1.0f) t = 1.0f;
    return -TAJO_ALTURA * (1.0f - t);
}

//Centro de la cara del heroe ahorita
Vector2 cara_heroe_actual(void)
{
    return (Vector2){CARA_HEROE.x, CARA_HEROE.y + desplazamiento_heroe()};
}

//Angulo de la espada durante el corte
float angulo_espada(void)
{
    float t = (tiempo_tajo - TAJO_SUBIDA) / TAJO_CORTE;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return -ANGULO_TAJO + 2.0f * ANGULO_TAJO * t;
}

//De donde sale la espada
Vector2 mano_heroe(void)
{
    Vector2 cara = cara_heroe_actual();
    return (Vector2){cara.x, cara.y - RADIO_CARA_HEROE};
}

//Punta de la espada (para la colision)
Vector2 punta_espada(void)
{
    Vector2 mano = mano_heroe();
    float a = angulo_espada() * DEG2RAD;
    return (Vector2){mano.x + sinf(a) * LARGO_ESPADA, mano.y - cosf(a) * LARGO_ESPADA};
}

//Empieza un espadazo
void iniciar_tajo(void)
{
    tiempo_tajo = 0.0f;
    tajo_pego = 0;
}

//Lanza el ataque del enemigo actual en casillas libres del arreglo
void lanzar_ataque_enemigo(int dano_medios)
{
    TipoAtaque tipo = enemigo_actual->tipo_ataque;

    int cuantos = (tipo == ATAQUE_BALLESTA) ? 2 : 1; //la ballesta lanza 2 flechas

    for (int n = 0; n < cuantos; n++)
    {
        int libre = -1;
        for (int i = 0; i < MAX_ATAQUES; i++)
        {
            if (!ataques[i].activo) { libre = i; break; }
        }

        int dano = dano_medios;
        if (tipo == ATAQUE_BALLESTA) dano = (n == 0) ? (dano_medios + 1) / 2 : dano_medios / 2;

        //Sin casilla libre el dano se aplica directo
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
            a->velocidad = 450.0f;
            a->espera = 0.0f;
        }
        else if (tipo == ATAQUE_BALLESTA)
        {
            a->velocidad = 900.0f;
            a->espera = 0.12f * n;
        }
        else
        {
            a->velocidad = 380.0f;
            a->espera = 0.25f;
        }
    }
}

//Mueve el espadazo y los ataques y revisa colisiones
void actualizar_ataques(float dt)
{
    if (tiempo_tajo >= 0.0f)
    {
        tiempo_tajo += dt;

        int cortando = tiempo_tajo >= TAJO_SUBIDA && tiempo_tajo <= TAJO_SUBIDA + TAJO_CORTE;
        if (cortando && !tajo_pego && CheckCollisionPointCircle(punta_espada(), CARA_ENEMIGO, RADIO_CARA_ENEMIGO))
        {
            tajo_pego = 1;
            sacudida_enemigo = DURACION_SACUDIDA;
            marca_corte = 0.35f;
        }

        if (tiempo_tajo > TAJO_SUBIDA + TAJO_CORTE + TAJO_REGRESO) tiempo_tajo = -1.0f;
    }

    //El dano se aplica cuando el ataque llega a la cara del heroe
    Vector2 cara_heroe = cara_heroe_actual();
    for (int i = 0; i < MAX_ATAQUES; i++)
    {
        Ataque *a = &ataques[i];
        if (!a->activo) continue;

        if (a->espera > 0.0f)
        {
            a->espera -= dt;
            continue;
        }

        a->t += dt;
        a->pos.y = a->inicio.y + a->velocidad * a->t;
        a->pos.x = a->inicio.x;
        if (a->tipo == ATAQUE_ORBE)
        {
            a->pos.x += sinf(a->t * 12.0f) * 40.0f;
        }

        float radio = (a->tipo == ATAQUE_ORBE) ? 14.0f : 6.0f;
        if (CheckCollisionCircles(a->pos, radio, cara_heroe, RADIO_CARA_HEROE))
        {
            a->activo = 0;
            sacudida_heroe = DURACION_SACUDIDA;
            heroe.vida_medios -= a->dano_medios;
            cambiar_expresion_heroe(EXPRESION_TRISTE, 0.7f);
        }
    }

    if (sacudida_enemigo > 0.0f) sacudida_enemigo -= dt;
    if (sacudida_heroe > 0.0f) sacudida_heroe -= dt;
    if (marca_corte > 0.0f) marca_corte -= dt;
}

//0 = perfecto, 1 = bien, 2 = fallo
void calificar_nota(int tipo)
{
    if (tipo == 0)
    {
        perfectos++;
        juicio_texto = "PERFECTO";
        juicio_color = SKYBLUE;
        iniciar_tajo();
        cambiar_expresion_heroe(EXPRESION_FELIZ, 0.5f);
        cambiar_expresion_brujo(EXPRESION_TRISTE, 0.6f);
    }
    else if (tipo == 1)
    {
        buenos++;
        juicio_texto = "BIEN";
        juicio_color = GREEN;
        iniciar_tajo();
        lanzar_ataque_enemigo(1);
        cambiar_expresion_heroe(EXPRESION_ENOJADA, 0.5f);
        cambiar_expresion_brujo(EXPRESION_ENOJADA, 0.6f);
    }
    else
    {
        fallos++;
        juicio_texto = "FALLO";
        juicio_color = RED;
        lanzar_ataque_enemigo(2);
        cambiar_expresion_brujo(EXPRESION_FELIZ, 0.8f); //el brujo se rie cuando fallas
    }

    juicio_pos = nota_de(nota_actual)->pos;
    juicio_inicio = tiempo_combate;

    nota_actual++;
}

//Califica el clic segun que tan lejos del golpe fue
void revisar_clic(void)
{
    int pico = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_X);
    if (!pico) return;
    if (nota_actual >= total_notas()) return;

    float falta = tiempo_de_nota(nota_actual) - tiempo_combate;
    if (falta > TIEMPO_APARICION) return;

    if (!CheckCollisionPointCircle(GetMousePosition(), nota_de(nota_actual)->pos, RADIO_NOTA)) return;

    float error = fabsf(falta);

    if (error <= VENTANA_PERFECTO) calificar_nota(0);
    else if (error <= VENTANA_BIEN) calificar_nota(1);
    else calificar_nota(2);
}

//Cancion, clics, ataques, mascara y notas perdidas
void actualizar_combate(float dt)
{
    if (musica_pausada && musica_cargada)
    {
        ResumeMusicStream(musica_combate);
        musica_pausada = 0;
    }

    if (IsKeyPressed(KEY_P))
    {
        if (musica_cargada) PauseMusicStream(musica_combate);
        musica_pausada = 1;
        pila_push(&pila, ESTADO_PAUSA);
        return;
    }

    tiempo_partida += dt;
    tiempo_nivel += dt;

    if (musica_cargada)
    {
        UpdateMusicStream(musica_combate);

        //Termino la cancion: ganamos
        if (!IsMusicStreamPlaying(musica_combate))
        {
            ganar_combate();
            return;
        }

        tiempo_combate = GetMusicTimePlayed(musica_combate); //el reloj del combate es la cancion
    }
    else
    {
        tiempo_combate += dt;

        //Sin cancion: se gana 2 segundos despues de la ultima nota
        float fin = total_notas() > 0 ? tiempo_de_nota(total_notas() - 1) + 2.0f : 5.0f;
        if (tiempo_combate > fin)
        {
            ganar_combate();
            return;
        }
    }

    revisar_clic();

    actualizar_ataques(dt);

    if (tiempo_expresion > 0.0f)
    {
        tiempo_expresion -= dt;
        if (tiempo_expresion <= 0.0f) rostro_poner_expresion(&mascara_heroe, EXPRESION_SERIA);
    }
    rostro_actualizar(&mascara_heroe, dt);
    rostro_dibujar_en_lienzo(&mascara_heroe, sinf(tiempo_combate * 1.5f) * 12.0f);

    if (enemigo_actual->es_brujo)
    {
        if (tiempo_expresion_brujo > 0.0f)
        {
            tiempo_expresion_brujo -= dt;
            if (tiempo_expresion_brujo <= 0.0f) rostro_poner_expresion(&cara_brujo, EXPRESION_SERIA);
        }
        rostro_actualizar(&cara_brujo, dt);
        rostro_dibujar_en_lienzo(&cara_brujo, sinf(tiempo_combate * 1.1f) * 15.0f);
    }

    //Notas que ya pasaron sin clic cuentan como fallo
    while (nota_actual < total_notas() && tiempo_combate > tiempo_de_nota(nota_actual) + VENTANA_BIEN)
    {
        calificar_nota(2);
    }

    if (heroe.vida_medios <= 0)
    {
        perder_combate();
    }
}

//Dibuja la espada en arco
void dibujar_tajo(void)
{
    if (marca_corte > 0.0f)
    {
        float alpha = marca_corte / 0.35f;
        Vector2 desde = {CARA_ENEMIGO.x - 70, CARA_ENEMIGO.y - 55};
        Vector2 hasta = {CARA_ENEMIGO.x + 70, CARA_ENEMIGO.y + 55};
        DrawLineEx(desde, hasta, 8, Fade(RED, alpha));
        DrawLineEx(desde, hasta, 3, Fade(RAYWHITE, alpha));
    }

    if (tiempo_tajo < 0.0f || tiempo_tajo > TAJO_SUBIDA + TAJO_CORTE) return;

    Vector2 mano = mano_heroe();
    float angulo = angulo_espada();

    Rectangle hoja = {mano.x, mano.y, 12, LARGO_ESPADA};
    DrawRectanglePro(hoja, (Vector2){6, LARGO_ESPADA}, angulo, (Color){220, 225, 235, 255});
    Rectangle guarda = {mano.x, mano.y, 44, 8};
    DrawRectanglePro(guarda, (Vector2){22, 4}, angulo, GOLD);

    if (tiempo_tajo >= TAJO_SUBIDA)
    {
        DrawRing(mano, LARGO_ESPADA - 10, LARGO_ESPADA, 270 - ANGULO_TAJO, 270 + angulo, 30, Fade(SKYBLUE, 0.5f));
    }
}

//Lanza, flechas u orbe
void dibujar_ataques_enemigo(void)
{
    for (int i = 0; i < MAX_ATAQUES; i++)
    {
        const Ataque *a = &ataques[i];
        if (!a->activo) continue;

        Vector2 p = a->pos;

        if (a->espera > 0.0f)
        {
            if (a->tipo == ATAQUE_ORBE)
            {
                float r = 14.0f + a->espera * 120.0f;
                DrawRing(p, r - 3, r, 0, 360, 40, Fade((Color){170, 80, 220, 255}, 0.8f));
            }
            continue;
        }

        if (a->tipo == ATAQUE_LANZA)
        {
            DrawLineEx((Vector2){p.x, p.y - 90}, (Vector2){p.x, p.y - 14}, 6, (Color){130, 90, 50, 255});
            DrawTriangle((Vector2){p.x - 9, p.y - 16}, p, (Vector2){p.x + 9, p.y - 16}, LIGHTGRAY);
        }
        else if (a->tipo == ATAQUE_BALLESTA)
        {
            DrawLineEx((Vector2){p.x, p.y - 45}, (Vector2){p.x, p.y - 8}, 3, BEIGE);
            DrawTriangle((Vector2){p.x - 5, p.y - 10}, p, (Vector2){p.x + 5, p.y - 10}, LIGHTGRAY);
            DrawLineEx((Vector2){p.x, p.y - 45}, (Vector2){p.x - 6, p.y - 54}, 2, RED);
            DrawLineEx((Vector2){p.x, p.y - 45}, (Vector2){p.x + 6, p.y - 54}, 2, RED);
        }
        else
        {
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

//Marco con el nombre y la cara (el rostro 3D o un circulo)
void dibujar_retrato(Rectangle r, const char *nombre, Color color_cara, const Rostro *cara)
{
    DrawRectangleRec(r, (Color){25, 25, 35, 255});
    DrawRectangleLinesEx(r, 3, PINK);

    float cx = r.x + r.width / 2;
    float cy = r.y + r.height / 2 - 10;
    float radio = r.height * 0.32f;

    if (cara != NULL)
    {
        float lado = r.height * 0.85f;
        Rectangle origen = {0, 0, (float)cara->lienzo.texture.width, -(float)cara->lienzo.texture.height};
        Rectangle destino = {cx - lado / 2, cy - lado / 2, lado, lado};
        DrawTexturePro(cara->lienzo.texture, origen, destino, (Vector2){0, 0}, 0.0f, WHITE);
    }
    else
    {
        DrawCircle((int)cx, (int)cy, radio, color_cara);
        DrawCircle((int)(cx - radio * 0.35f), (int)(cy - radio * 0.15f), radio * 0.12f, BLACK);
        DrawCircle((int)(cx + radio * 0.35f), (int)(cy - radio * 0.15f), radio * 0.12f, BLACK);
    }

    texto_dibujar(nombre, (int)(cx - texto_medir(nombre, 22) / 2), (int)(r.y + r.height - 28), 22, RAYWHITE);
}

//Un circulo con su anillo que se va cerrando
void dibujar_nota(int n)
{
    float falta = tiempo_de_nota(n) - tiempo_combate;
    if (falta > TIEMPO_APARICION) return;

    float progreso = 1.0f - falta / TIEMPO_APARICION;
    if (progreso > 1.0f) progreso = 1.0f;

    float radio_anillo = RADIO_NOTA * 3.0f + (RADIO_NOTA - RADIO_NOTA * 3.0f) * progreso;

    float alpha = progreso;

    Color color_circulo = (n == nota_actual) ? PINK : (Color){150, 90, 200, 255};
    Vector2 pos = nota_de(n)->pos;

    DrawCircleV(pos, RADIO_NOTA, Fade(color_circulo, alpha));
    DrawCircleLinesV(pos, RADIO_NOTA, Fade(RAYWHITE, alpha));
    DrawRing(pos, radio_anillo - 3, radio_anillo, 0, 360, 40, Fade(RAYWHITE, alpha));

    const char *texto = TextFormat("%d", n + 1);
    texto_dibujar(texto, (int)(pos.x - texto_medir(texto, 40) / 2), (int)(pos.y - 20), 40, Fade(RAYWHITE, alpha));
}

//Las notas visibles (de atras para adelante)
void dibujar_notas(void)
{
    if (nota_actual >= total_notas()) return;

    int ultima = nota_actual;
    while (ultima + 1 < total_notas() && tiempo_de_nota(ultima + 1) - tiempo_combate <= TIEMPO_APARICION)
    {
        ultima++;
    }

    for (int n = ultima; n >= nota_actual; n--)
    {
        dibujar_nota(n);
    }
}

//Texto PERFECTO/BIEN/FALLO que sube y se desvanece
void dibujar_juicio(void)
{
    if (juicio_texto == NULL) return;

    float t = (tiempo_combate - juicio_inicio) / DURACION_JUICIO;
    if (t > 1.0f) return;

    float alpha = 1.0f - t;
    int y = (int)(juicio_pos.y - RADIO_NOTA - 30 - t * 30);
    int x = (int)(juicio_pos.x - texto_medir(juicio_texto, 30) / 2);
    texto_dibujar(juicio_texto, x, y, 30, Fade(juicio_color, alpha));
}

//Retratos, barra del tiempo, notas, ataques y HUD
void dibujar_combate(void)
{
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){35, 20, 45, 255});

    Rectangle marco_enemigo = MARCO_ENEMIGO;
    Rectangle marco_heroe = MARCO_HEROE;
    marco_heroe.y += desplazamiento_heroe();
    if (sacudida_enemigo > 0.0f) marco_enemigo.x += sinf(sacudida_enemigo * 80.0f) * 8.0f * (sacudida_enemigo / DURACION_SACUDIDA);
    if (sacudida_heroe > 0.0f) marco_heroe.x += sinf(sacudida_heroe * 80.0f) * 8.0f * (sacudida_heroe / DURACION_SACUDIDA);
    dibujar_retrato(marco_enemigo, enemigo_actual->nombre, enemigo_actual->color, enemigo_actual->es_brujo ? &cara_brujo : NULL);

    if (sacudida_enemigo > 0.0f) DrawRectangleRec(marco_enemigo, Fade(RED, 0.35f * sacudida_enemigo / DURACION_SACUDIDA));

    Rectangle barra = {40, 355, 320, 22};
    float duracion = musica_cargada ? GetMusicTimeLength(musica_combate) : 0.0f;
    float proporcion = (duracion > 0.0f) ? tiempo_combate / duracion : 0.0f;
    if (proporcion > 1.0f) proporcion = 1.0f;
    DrawRectangleRec(barra, (Color){70, 70, 80, 255});
    DrawRectangle((int)barra.x, (int)barra.y, (int)(barra.width * proporcion), (int)barra.height, PINK);
    DrawRectangleLinesEx(barra, 2, RAYWHITE);

    int seg = (int)tiempo_combate;
    int seg_total = (int)duracion;
    const char *texto_tiempo = TextFormat("%d:%02d / %d:%02d", seg / 60, seg % 60, seg_total / 60, seg_total % 60);
    texto_dibujar(texto_tiempo, (int)(barra.x + barra.width / 2 - texto_medir(texto_tiempo, 20) / 2), (int)barra.y + 2, 20, RAYWHITE);

    dibujar_retrato(marco_heroe, "Heroe", (Color){200, 60, 60, 255}, &mascara_heroe);
    if (sacudida_heroe > 0.0f) DrawRectangleRec(marco_heroe, Fade(RED, 0.35f * sacudida_heroe / DURACION_SACUDIDA));

    dibujar_hud(90.0f, 635.0f);
    dibujar_cronometro();

    dibujar_ataques_enemigo();
    dibujar_tajo();

    DrawRectangleRec(AREA_RITMO, (Color){20, 12, 28, 255});
    DrawRectangleLinesEx(AREA_RITMO, 3, PINK);

    BeginScissorMode((int)AREA_RITMO.x, (int)AREA_RITMO.y, (int)AREA_RITMO.width, (int)AREA_RITMO.height);
        dibujar_notas();
        dibujar_juicio();
    EndScissorMode();

    if (tiempo_combate < tiempo_de_nota(0) - TIEMPO_APARICION)
    {
        const char *aviso = "Preparate...";
        texto_dibujar(aviso, (int)(AREA_RITMO.x + AREA_RITMO.width / 2 - texto_medir(aviso, 40) / 2), 330, 40, RAYWHITE);
    }

    texto_dibujar(TextFormat("Perfectos: %d   Bien: %d   Fallos: %d", perfectos, buenos, fallos), (int)AREA_RITMO.x + 15, (int)AREA_RITMO.y + 12, 20, RAYWHITE);
    texto_dibujar("Clic / Z / X: picar   P: pausa", (int)AREA_RITMO.x + 15, (int)AREA_RITMO.y + 36, 20, GRAY);

    if (!musica_cargada)
    {
        texto_dibujar(TextFormat("No se encontro la cancion: %s", enemigo_actual->partitura->archivo_musica),
                 (int)AREA_RITMO.x + 15, (int)(AREA_RITMO.y + AREA_RITMO.height) - 35, 20, RED);
    }
}


//Estado: TUTORIAL
//Sale del tutorial y empieza el combate
void terminar_tutorial(void)
{
    tutorial_visto = 1;
    pila_pop(&pila);
    iniciar_combate(enemigo_tutorial);
    enemigo_tutorial = NULL;
}

//Cambiar de pantalla con clic o saltar con S
void actualizar_tutorial(float dt)
{
    tiempo_tutorial += dt;

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (pantalla_tutorial < NUM_PANTALLAS_TUTORIAL - 1)
        {
            pantalla_tutorial++;
            tiempo_tutorial = 0.0f;
        }
        else
        {
            terminar_tutorial();
        }
    }
    else if (IsKeyPressed(KEY_BACKSPACE) && pantalla_tutorial > 0)
    {
        pantalla_tutorial--;
        tiempo_tutorial = 0.0f;
    }
    else if (IsKeyPressed(KEY_S))
    {
        terminar_tutorial();
    }
}

//Circulo de ejemplo para las animaciones
void dibujar_circulo_ejemplo(Vector2 pos, float progreso)
{
    float radio_anillo = RADIO_NOTA * 3.0f + (RADIO_NOTA - RADIO_NOTA * 3.0f) * progreso;
    DrawCircleV(pos, RADIO_NOTA, Fade(PINK, progreso));
    DrawCircleLinesV(pos, RADIO_NOTA, Fade(RAYWHITE, progreso));
    DrawRing(pos, radio_anillo - 3, radio_anillo, 0, 360, 40, Fade(RAYWHITE, progreso));
}

//Animacion de cada pantalla
void dibujar_demo_tutorial(int pantalla, float t, float cx, float cy)
{
    if (pantalla == 0)
    {
        float proporcion = fmodf(t, 4.0f) / 4.0f;
        Rectangle barra = {cx - 250, cy - 15, 500, 30};
        DrawRectangleRec(barra, (Color){70, 70, 80, 255});
        DrawRectangle((int)barra.x, (int)barra.y, (int)(barra.width * proporcion), (int)barra.height, PINK);
        DrawRectangleLinesEx(barra, 2, RAYWHITE);

        if (proporcion > 0.85f)
        {
            const char *texto = "Enemigo derrotado!";
            texto_dibujar(texto, (int)(cx - texto_medir(texto, 30) / 2), (int)(cy + 35), 30, SKYBLUE);
        }
    }
    else if (pantalla == 1)
    {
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
            float d = (ciclo - 1.5f) / 0.5f;
            DrawCircleLinesV(pos, RADIO_NOTA + d * 40, Fade(SKYBLUE, 1.0f - d));
            texto_dibujar("PERFECTO", (int)(cx - texto_medir("PERFECTO", 30) / 2), (int)(cy - RADIO_NOTA - 40 - d * 20), 30, Fade(SKYBLUE, 1.0f - d));
        }

        DrawTriangle((Vector2){cx + 10, cy + 5}, (Vector2){cx + 14, cy + 30}, (Vector2){cx + 28, cy + 22}, RAYWHITE);
    }
    else if (pantalla == 2)
    {
        const char *nombres[3] = {"PERFECTO", "BIEN", "FALLO"};
        const char *efectos[3] = {"no pierdes vida", "-1/2 corazon", "-1 corazon"};
        Color colores[3] = {SKYBLUE, GREEN, RED};
        int medios_que_quedan[3] = {2, 1, 0};

        for (int i = 0; i < 3; i++)
        {
            float x = cx + (i - 1) * 230;
            texto_dibujar(nombres[i], (int)(x - texto_medir(nombres[i], 30) / 2), (int)(cy - 60), 30, colores[i]);

            dibujar_corazon_vida(x - 18, cy - 10, 36, medios_que_quedan[i]);

            texto_dibujar(efectos[i], (int)(x - texto_medir(efectos[i], 20) / 2), (int)(cy + 40), 20, LIGHTGRAY);
        }
    }
    else if (pantalla == 3)
    {
        int medios = VIDA_MAX_MEDIOS - ((int)(t * 2.0f) % (VIDA_MAX_MEDIOS + 1));
        float ancho = 5 * 36 + 4 * 8;
        dibujar_vidas(cx - ancho / 2, cy - 18, medios);

        if (medios == 0)
        {
            texto_dibujar("Perdiste", (int)(cx - texto_medir("Perdiste", 30) / 2), (int)(cy + 35), 30, RED);
        }
    }
    else
    {
        float latido = fmodf(t, 0.6f) / 0.6f;
        float radio = RADIO_NOTA * (1.0f + 0.25f * (1.0f - latido));
        DrawCircleV((Vector2){cx, cy}, radio, PINK);
        texto_dibujar("GO", (int)(cx - texto_medir("GO", 40) / 2), (int)(cy - 20), 40, RAYWHITE);
    }
}

//Titulo, explicacion y animacion
void dibujar_tutorial(void)
{
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){35, 20, 45, 255});

    Rectangle panel = {190, 90, 900, 540};
    DrawRectangleRec(panel, (Color){20, 12, 28, 255});
    DrawRectangleLinesEx(panel, 3, PINK);

    float alpha = tiempo_tutorial / 0.3f;
    if (alpha > 1.0f) alpha = 1.0f;

    const PantallaTutorial *p = &PANTALLAS_TUTORIAL[pantalla_tutorial];
    float cx = panel.x + panel.width / 2;

    texto_dibujar("TUTORIAL", (int)(cx - texto_medir("TUTORIAL", 20) / 2), (int)panel.y + 20, 20, GRAY);
    texto_dibujar(p->titulo, (int)(cx - texto_medir(p->titulo, 40) / 2), (int)panel.y + 55, 40, Fade(PINK, alpha));
    texto_dibujar(p->linea1, (int)(cx - texto_medir(p->linea1, 24) / 2), (int)panel.y + 120, 24, Fade(RAYWHITE, alpha));
    texto_dibujar(p->linea2, (int)(cx - texto_medir(p->linea2, 24) / 2), (int)panel.y + 155, 24, Fade(RAYWHITE, alpha));

    dibujar_demo_tutorial(pantalla_tutorial, tiempo_tutorial, cx, panel.y + 320);

    for (int i = 0; i < NUM_PANTALLAS_TUTORIAL; i++)
    {
        float x = cx + (i - (NUM_PANTALLAS_TUTORIAL - 1) / 2.0f) * 30;
        DrawCircle((int)x, (int)(panel.y + panel.height - 70), 7, (i == pantalla_tutorial) ? PINK : (Color){80, 80, 95, 255});
    }

    const char *ayuda = (pantalla_tutorial == NUM_PANTALLAS_TUTORIAL - 1)
        ? "Enter: empezar el combate   Retroceso: anterior"
        : "Enter o clic: siguiente   Retroceso: anterior   S: saltar";
    texto_dibujar(ayuda, (int)(cx - texto_medir(ayuda, 20) / 2), (int)(panel.y + panel.height - 40), 20, GRAY);
}


//Estado: RESULTADO

//Se cierra con clic despues de 1 segundo
void actualizar_resultado(float dt)
{
    tiempo_resultado += dt;

    if (tiempo_resultado < 1.0f) return;

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        pila_pop(&pila);
    }
}

//Un renglon de la tabla que aparece poco a poco
void dibujar_renglon(const char *nombre, const char *valor, Color color, float y, float aparece)
{
    float alpha = (tiempo_resultado - aparece) / 0.3f;
    if (alpha <= 0.0f) return;
    if (alpha > 1.0f) alpha = 1.0f;

    texto_dibujar(nombre, 420, (int)y, 30, Fade(LIGHTGRAY, alpha));
    texto_dibujar(valor, 760 - texto_medir(valor, 30), (int)y, 30, Fade(color, alpha));
}

//Victoria o derrota con el puntaje
void dibujar_resultado(void)
{
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){35, 20, 45, 255});

    float t = tiempo_resultado / 0.5f;
    if (t > 1.0f) t = 1.0f;
    const char *titulo = resultado_gano ? "VICTORIA" : "DERROTA";
    Color color_titulo = resultado_gano ? SKYBLUE : RED;
    int y_titulo = (int)(60 + 30 * t);
    texto_dibujar(titulo, ANCHO_VENTANA / 2 - texto_medir(titulo, 80) / 2, y_titulo, 80, Fade(color_titulo, t));

    const char *sub;
    if (!resultado_con_puntos) sub = "Te quedaste sin corazones";
    else if (resultado_gano) sub = TextFormat("Derrotaste a %s", resultado_enemigo);
    else sub = TextFormat("%s te derroto", resultado_enemigo);
    texto_dibujar(sub, ANCHO_VENTANA / 2 - texto_medir(sub, 28) / 2, 190, 28, Fade(RAYWHITE, t));

    if (resultado_con_puntos)
    {
        float precision = calcular_precision();
        dibujar_renglon("Perfectos", TextFormat("%d", perfectos), SKYBLUE, 270, 0.6f);
        dibujar_renglon("Bien", TextFormat("%d", buenos), GREEN, 315, 0.85f);
        dibujar_renglon("Fallos", TextFormat("%d", fallos), RED, 360, 1.1f);
        dibujar_renglon("Puntaje", TextFormat("%d", calcular_puntaje()), PINK, 425, 1.35f);
        dibujar_renglon("Precision", TextFormat("%.1f%%", precision), PINK, 470, 1.6f);

        float a = (tiempo_resultado - 1.9f) / 0.3f;
        if (a > 0.0f)
        {
            if (a > 1.0f) a = 1.0f;
            const char *letra = calcular_calificacion(precision);
            texto_dibujar("Calificacion", 880 - texto_medir("Calificacion", 24) / 2, 275, 24, Fade(LIGHTGRAY, a));
            texto_dibujar(letra, 880 - texto_medir(letra, 160) / 2, 310, 160, Fade(PINK, a));
        }
    }

    if (archivo_partida != NULL && tiempo_resultado >= 1.0f)
    {
        const char *guardado = TextFormat("Partida guardada en %s", archivo_partida);
        texto_dibujar(guardado, ANCHO_VENTANA / 2 - texto_medir(guardado, 18) / 2, 560, 18, LIGHTGRAY);
        texto_dibujar(mensaje_subida, ANCHO_VENTANA / 2 - texto_medir(mensaje_subida, 18) / 2, 585, 18, cuenta_activa() ? GOLD : GRAY);
    }

    if (tiempo_resultado >= 1.0f)
    {
        const char *ayuda = resultado_gano ? "Enter: continuar" : "Enter: volver al menu";
        texto_dibujar(ayuda, ANCHO_VENTANA / 2 - texto_medir(ayuda, 24) / 2, 600, 24, GRAY);
    }
}


//Estado: PAUSA
void actualizar_pausa(void)
{
    if (IsKeyPressed(KEY_P))
    {
        pila_pop(&pila);
    }
    else if (IsKeyPressed(KEY_M))
    {
        pila_vaciar(&pila);
        pila_push(&pila, ESTADO_MENU);
    }
}

void dibujar_pausa(void)
{
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){0, 0, 0, 160});

    const char *titulo = "PAUSA";
    texto_dibujar(titulo, ANCHO_VENTANA / 2 - texto_medir(titulo, 60) / 2, 280, 60, PINK);

    const char *ayuda = "P: continuar     M: menu principal";
    texto_dibujar(ayuda, ANCHO_VENTANA / 2 - texto_medir(ayuda, 24) / 2, 370, 24, RAYWHITE);
}


//Estado: MENU
//Rectangulo de cada opcion
Rectangle rect_opcion(int i)
{
    return (Rectangle){ANCHO_VENTANA / 2 - 160, 330 + i * 70, 320, 54};
}

//Que hace cada opcion
void elegir_opcion(int opcion)
{
    if (opcion == 0 || opcion == 1 || opcion == 2)
    {
        if (primer_nivel == NULL && opcion != 2) return; //no se pudieron leer los niveles
        nombre_con_cinematica = (opcion == 0); //"Jugar" se salta la cinematica
        nombre_para_libre = (opcion == 2);
        cuenta_salir();
        hay_puente = cuenta_hay_puente();
        campo_nombre = 0;
        largo_clave = 0;
        clave_jugador[0] = '\0';
        error_nombre[0] = '\0';
        pila_push(&pila, ESTADO_NOMBRE);
    }
    else
    {
        salir = 1;
    }
}

//Flechas, Enter o mouse
void actualizar_menu(void)
{
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
    {
        opcion_menu = (opcion_menu + 1) % NUM_OPCIONES;
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
    {
        opcion_menu = (opcion_menu + NUM_OPCIONES - 1) % NUM_OPCIONES;
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
    {
        elegir_opcion(opcion_menu);
    }

    Vector2 mouse = GetMousePosition();
    for (int i = 0; i < NUM_OPCIONES; i++)
    {
        if (CheckCollisionPointRec(mouse, rect_opcion(i)))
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
    const char *titulo = "OSU ADVENTURE";
    texto_dibujar(titulo, ANCHO_VENTANA / 2 - texto_medir(titulo, 70) / 2, 150, 70, PINK);

    const char *subtitulo = "La mascara de la mala suerte";
    texto_dibujar(subtitulo, ANCHO_VENTANA / 2 - texto_medir(subtitulo, 24) / 2, 235, 24, LIGHTGRAY);

    for (int i = 0; i < NUM_OPCIONES; i++)
    {
        Rectangle r = rect_opcion(i);
        int elegida = (i == opcion_menu);

        DrawRectangleRec(r, elegida ? (Color){90, 60, 140, 255} : (Color){50, 50, 65, 255});
        DrawRectangleLinesEx(r, 2, elegida ? PINK : GRAY);

        int ancho_texto = texto_medir(OPCIONES_MENU[i], 28);
        texto_dibujar(OPCIONES_MENU[i], (int)(r.x + r.width / 2 - ancho_texto / 2), (int)(r.y + 13), 28, elegida ? PINK : RAYWHITE);
    }

    if (juego_terminado)
    {
        const char *fin = "Terminaste la historia!";
        texto_dibujar(fin, ANCHO_VENTANA / 2 - texto_medir(fin, 28) / 2, 280, 28, GOLD);
    }
    if (primer_nivel == NULL)
    {
        const char *error = "No se encontraron los niveles en assets/niveles/";
        texto_dibujar(error, ANCHO_VENTANA / 2 - texto_medir(error, 20) / 2, 280, 20, RED);
    }

    texto_dibujar("Flechas o mouse para elegir, Enter para aceptar", 10, ALTO_VENTANA - 30, 20, GRAY);
}


//Estado: NOMBRE
//Usuario: letras, numeros y _ (3 a 20), igual que en la base de datos (pattern ^[A-Za-z0-9_]+$). El espacio se escribe como _
//Contrasena: si se deja vacia se juega como invitado (la partida solo se guarda en la compu)
void empezar_partida(void)
{
    memset(clave_jugador, 0, sizeof(clave_jugador)); //la contrasena ya no se necesita aqui
    largo_clave = 0;
    pila_pop(&pila);
    if (nombre_para_libre)
    {
        pila_push(&pila, ESTADO_LIBRE);
        libre_empezar(nombre_jugador);
        return;
    }
    reiniciar_mundo();
    pila_push(&pila, ESTADO_EXPLORACION);
    if (nombre_con_cinematica) //la cinematica encima del mapa
    {
        pila_push(&pila, ESTADO_CINEMATICA);
        cinematica_empezar(0);
    }
}

void actualizar_nombre(void)
{
    //El frame pasado se dibujo "Conectando...", ahora si se llama al puente (tarda un poco)
    if (conectando)
    {
        conectando = 0;
        if (cuenta_entrar(nombre_jugador, clave_jugador))
        {
            empezar_partida();
        }
        else
        {
            snprintf(error_nombre, sizeof(error_nombre), "%s", cuenta_mensaje());
        }
        return;
    }

    int c = GetCharPressed(); //regresa las teclas escritas en este frame, una por una
    while (c > 0)
    {
        error_nombre[0] = '\0'; //al volver a escribir se quita el error
        if (campo_nombre == 0)
        {
            if (c == ' ') c = '_';
            int valido = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
            if (valido && largo_nombre < MAX_NOMBRE_JUGADOR)
            {
                nombre_jugador[largo_nombre++] = (char)c;
                nombre_jugador[largo_nombre] = '\0';
            }
        }
        else if (c > 32 && c < 127 && largo_clave < (int)sizeof(clave_jugador) - 1)
        {
            clave_jugador[largo_clave++] = (char)c;
            clave_jugador[largo_clave] = '\0';
        }
        c = GetCharPressed();
    }

    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))
    {
        if (campo_nombre == 0 && largo_nombre > 0) nombre_jugador[--largo_nombre] = '\0';
        if (campo_nombre == 1 && largo_clave > 0) clave_jugador[--largo_clave] = '\0';
    }

    if ((IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_UP)) && hay_puente)
    {
        campo_nombre = 1 - campo_nombre;
    }

    if (IsKeyPressed(KEY_ESCAPE))
    {
        memset(clave_jugador, 0, sizeof(clave_jugador));
        largo_clave = 0;
        pila_pop(&pila); //regresa al menu
        return;
    }

    //Enter: sin contrasena = invitado, con contrasena = se revisa con el puente
    if (IsKeyPressed(KEY_ENTER) && largo_nombre >= MIN_NOMBRE_JUGADOR)
    {
        error_nombre[0] = '\0';
        if (largo_clave == 0) empezar_partida();
        else conectando = 1;
    }
}

void dibujar_campo(Rectangle caja, const char *etiqueta, const char *texto, int activo)
{
    texto_dibujar(etiqueta, (int)caja.x, (int)caja.y - 30, 24, activo ? RAYWHITE : GRAY);
    DrawRectangleRec(caja, (Color){20, 12, 28, 255});
    DrawRectangleLinesEx(caja, 3, activo ? PINK : DARKGRAY);
    texto_dibujar(texto, (int)caja.x + 20, (int)caja.y + 14, 34, RAYWHITE); //34 para que salga en MedievalSharp (se ven mayusculas y minusculas)
    if (activo && ((int)(GetTime() * 2)) % 2 == 0) //cursor que parpadea
    {
        texto_dibujar("_", (int)caja.x + 24 + texto_medir(texto, 34), (int)caja.y + 14, 34, PINK);
    }
}

void dibujar_nombre(void)
{
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){35, 20, 45, 255});
    const char *titulo = "Como te llamas, heroe?";
    texto_dibujar(titulo, ANCHO_VENTANA / 2 - texto_medir(titulo, 44) / 2, 130, 44, RAYWHITE);

    Rectangle caja_usuario = {ANCHO_VENTANA / 2.0f - 260, 250, 520, 64};
    dibujar_campo(caja_usuario, "Usuario", nombre_jugador, campo_nombre == 0);
    texto_dibujar(TextFormat("%d / %d", largo_nombre, MAX_NOMBRE_JUGADOR), (int)(caja_usuario.x + caja_usuario.width) - 70, (int)(caja_usuario.y + caja_usuario.height) + 8, 18, GRAY);

    //La contrasena se ve como asteriscos
    if (hay_puente)
    {
        char asteriscos[64];
        for (int i = 0; i < largo_clave; i++) asteriscos[i] = '*';
        asteriscos[largo_clave] = '\0';
        Rectangle caja_clave = {ANCHO_VENTANA / 2.0f - 260, 380, 520, 64};
        dibujar_campo(caja_clave, "Contrasena (vacia = invitado)", asteriscos, campo_nombre == 1);
    }
    else
    {
        const char *aviso = "Sin puente.txt: solo se puede jugar como invitado";
        texto_dibujar(aviso, ANCHO_VENTANA / 2 - texto_medir(aviso, 22) / 2, 400, 22, GRAY);
    }

    const char *ayuda;
    if (largo_nombre < MIN_NOMBRE_JUGADOR) ayuda = "Minimo 3 letras (letras, numeros y _)";
    else if (largo_clave > 0) ayuda = "Enter: entrar con tu cuenta   Tab: cambiar campo   Esc: regresar";
    else ayuda = hay_puente ? "Enter: jugar como invitado   Tab: cambiar campo   Esc: regresar" : "Enter: jugar como invitado   Esc: regresar";
    texto_dibujar(ayuda, ANCHO_VENTANA / 2 - texto_medir(ayuda, 22) / 2, 500, 22, GRAY);

    if (error_nombre[0] != '\0') texto_dibujar(error_nombre, ANCHO_VENTANA / 2 - texto_medir(error_nombre, 22) / 2, 540, 22, RED);
    if (conectando)
    {
        const char *texto = "Conectando...";
        texto_dibujar(texto, ANCHO_VENTANA / 2 - texto_medir(texto, 30) / 2, 580, 30, GOLD);
    }
}


//Estado: CINEMATICA
void actualizar_cinematica(float dt)
{
    if (cinematica_actualizar(dt))
    {
        pila_pop(&pila);
        if (cinematica_final)
        {
            cinematica_final = 0;
            juego_terminado = 1;
        }
    }
}


//Dibuja segun el estado del tope de la pila
void dibujar_estado(Estado estado)
{
    switch (estado)
    {
        case ESTADO_MENU: dibujar_menu(); break;
        case ESTADO_CINEMATICA: cinematica_dibujar(); break;
        case ESTADO_LIBRE: libre_dibujar(); break;
        case ESTADO_EXPLORACION: dibujar_exploracion(); break;
        case ESTADO_COMBATE: dibujar_combate(); break;
        case ESTADO_TUTORIAL: dibujar_tutorial(); break;
        case ESTADO_RESULTADO: dibujar_resultado(); break;
        case ESTADO_NOMBRE: dibujar_nombre(); break;
        case ESTADO_PAUSA:
            dibujar_estado(pila_debajo(&pila));
            dibujar_pausa();
            break;
    }
}


//Main
int main(void)
{
    //Ventana, audio y carpeta del proyecto
    InitWindow(ANCHO_VENTANA, ALTO_VENTANA, "Osu Adventure");

    SetTargetFPS(60);

    InitAudioDevice();

    ChangeDirectory(GetApplicationDirectory());
    ChangeDirectory("..");

    //Rostro, caballero y texturas (despues de InitWindow)
    rostro_iniciar_grafo();
    rostro_imprimir_resumen();
    rostro_crear(&mascara_heroe, 1);
    rostro_crear(&cara_brujo, 0); //la cara del brujo: mismo grafo, textura gris azulada
    caballero_cargar();
    cinematica_cargar(&mascara_heroe, &cara_brujo);
    texto_cargar();
    cargar_texturas_mapa();

    //Luces del mapa
    luz_poner_ambiente(LUZ_AMBIENTE);
    luz_poner_sol(SOL_DIRECCION, SOL_COLOR, SOL_INTENSIDAD);
    luz_poner_camara(DISTANCIA_CAMARA);

    //Niveles: se leen de los .txt y quedan en una lista ligada
    primer_nivel = niveles_cargar(LISTA_NIVELES);
    printf("Niveles en la lista: %d\n", niveles_contar(primer_nivel));

    SetExitKey(KEY_NULL); //ESC ya no cierra el juego

    reiniciar_mundo();

    //El juego empieza en el menu
    pila_iniciar(&pila);
    pila_push(&pila, ESTADO_MENU);

    //Ciclo principal: actualizar y dibujar el estado del tope de la pila
    while (!WindowShouldClose() && !salir)
    {
        float dt = GetFrameTime();

        switch (pila_tope(&pila))
        {
            case ESTADO_MENU: actualizar_menu(); break;
            case ESTADO_CINEMATICA: actualizar_cinematica(dt); break;
            case ESTADO_LIBRE: if (libre_actualizar(dt)) pila_pop(&pila); break;
            case ESTADO_EXPLORACION: actualizar_exploracion(dt); break;
            case ESTADO_PAUSA: actualizar_pausa(); break;
            case ESTADO_COMBATE: actualizar_combate(dt); break;
            case ESTADO_TUTORIAL: actualizar_tutorial(dt); break;
            case ESTADO_RESULTADO: actualizar_resultado(dt); break;
            case ESTADO_NOMBRE: actualizar_nombre(); break;
            default: break;
        }

        BeginDrawing();

            ClearBackground((Color){30, 30, 40, 255});

            dibujar_estado(pila_tope(&pila));

            DrawFPS(ANCHO_VENTANA - 90, 10);

        EndDrawing();
    }

    //Liberar todo
    pila_vaciar(&pila);
    detener_musica();
    rostro_destruir(&mascara_heroe);
    rostro_destruir(&cara_brujo);
    partituras_liberar();
    caballero_descargar();
    cinematica_descargar();
    texto_descargar();
    libre_terminar();
    descargar_texturas_mapa();
    niveles_liberar(primer_nivel);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
