/*
    Lo que comparten los archivos del juego: librerias, constantes, estructuras,
    las variables que usan varios estados (estan en main.c) y las funciones de cada archivo
*/
#ifndef JUEGO_H
#define JUEGO_H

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
#include "ritmo.h" //notas, calificar y puntaje (lo comparten el combate y el modo libre)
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
#define RADIO_NOTA 45.0f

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

//Tutorial
#define NUM_PANTALLAS_TUTORIAL 5
//Menu principal
#define NUM_OPCIONES 4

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

//Variables compartidas (definidas en main.c)
extern PilaEstados pila; //en que estado esta el juego
extern Heroe heroe;
extern Nivel *primer_nivel;
extern Nivel *nivel_actual;
extern int juego_terminado; //1 = vencio al ultimo enemigo y vio la cinematica final
extern int cinematica_final; //1 = la cinematica que se esta viendo es la del final
extern const Vector3 DISTANCIA_CAMARA; //distancia fija de la camara al heroe
extern Ritmo ritmo; //reloj, notas, contadores y juicio del combate (ritmo.c)
extern int pantalla_tutorial;
extern float tiempo_tutorial;
extern Enemigo *enemigo_tutorial;
extern int tutorial_visto;
extern int resultado_gano;
extern int resultado_con_puntos;
extern const char *resultado_enemigo;
extern float tiempo_resultado;
extern Rostro mascara_heroe;
extern Rostro cara_brujo;
extern char nombre_jugador[MAX_NOMBRE_JUGADOR + 1];
extern char mensaje_subida[256]; //si la partida se subio a la cuenta o no
extern float tiempo_partida; //segundos jugados (mapa y combate)
extern float tiempo_nivel; //segundos en el nivel actual
extern const char *archivo_partida; //ruta del JSON guardado (para mostrarla en el resultado)
extern int salir; //1 = termina el ciclo principal

//Funciones de exploracion.c
void cargar_texturas_mapa(void);
void descargar_texturas_mapa(void);
int choca_con_paredes(Vector3 pos, float tam);
void avisar(const char *texto);
void entrar_nivel(Nivel *n);
void reiniciar_mundo(void);
int toca(Vector3 p, float radio);
int revisar_objetos(void);
void actualizar_exploracion(float dt);
void dibujar_antorcha(const EnMuro *a);
void dibujar_reja(const Pared *p);
void dibujar_pocion(Vector3 p);
void dibujar_palanca(Vector3 p);
void dibujar_puerta(const Pared *p, Vector3 dir);
void dibujar_escalera(Vector3 pos, Vector3 dir);
void dibujar_maceta(Vector3 p);
void dibujar_arbol(Vector3 p);
void dibujar_columna(const Pared *p);
void dibujar_torre(Vector3 centro, float alto);
void dibujar_almenas(Vector3 centro, Vector3 tam);
void dibujar_estandarte(const EnMuro *e);
void dibujar_castillo(const Nivel *n);
void dibujar_fondo_3d(const Nivel *n);
void dibujar_corazon(float x, float y, float tam, Color color);
void dibujar_corazon_vida(float x, float y, float tam, int medios_de_este);
void dibujar_vidas(float x0, float y0, int medios);
void dibujar_hud(float x0, float y0);
void dibujar_cronometro(void);
void dibujar_exploracion(void);

//Funciones de combate.c
void detener_musica(void);
void empezar_musica(const char *archivo);
void iniciar_tutorial(Enemigo *enemigo);
void iniciar_combate(Enemigo *enemigo);
void mostrar_resultado(int gano, int con_puntos);
void guardar_resultado_nivel(int gano);
void subir_partida(void);
void ganar_combate(void);
void perder_combate(void);
void cambiar_expresion_heroe(Expresion e, float duracion);
void cambiar_expresion_brujo(Expresion e, float duracion);
float desplazamiento_heroe(void);
Vector2 cara_heroe_actual(void);
float angulo_espada(void);
Vector2 mano_heroe(void);
Vector2 punta_espada(void);
void iniciar_tajo(void);
void lanzar_ataque_enemigo(int dano_medios);
void actualizar_ataques(float dt);
void efectos_nota(int tipo);
void actualizar_combate(float dt);
void dibujar_tajo(void);
void dibujar_ataques_enemigo(void);
void dibujar_retrato(Rectangle r, const char *nombre, Color color_cara, const Rostro *cara);
void dibujar_combate(void);

//Funciones de pantallas.c
void terminar_tutorial(void);
void actualizar_tutorial(float dt);
void dibujar_circulo_ejemplo(Vector2 pos, float progreso);
void dibujar_demo_tutorial(int pantalla, float t, float cx, float cy);
void dibujar_tutorial(void);
void actualizar_resultado(float dt);
void dibujar_renglon(const char *nombre, const char *valor, Color color, float y, float aparece);
void dibujar_resultado(void);
void actualizar_pausa(void);
void dibujar_pausa(void);
Rectangle rect_opcion(int i);
void elegir_opcion(int opcion);
void actualizar_menu(void);
void dibujar_menu(void);
void empezar_partida(void);
void actualizar_nombre(void);
void dibujar_campo(Rectangle caja, const char *etiqueta, const char *texto, int activo);
void dibujar_nombre(void);

//Funciones de main.c
void actualizar_cinematica(float dt);
void dibujar_estado(Estado estado);

#endif
