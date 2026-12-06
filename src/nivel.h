/*
    Los niveles del juego como LISTA LIGADA

    Cada nivel se lee de un .txt (assets/niveles/) y se guarda en un nodo. El orden lo da lista.txt.
    Se usa lista ligada porque el numero de niveles no se sabe al compilar (sale del archivo)
    y siempre se avanza al siguiente (nivel = nivel->siguiente), nunca se brinca a la mitad

    Letras del mapa:
    # muro   T muro alto (torre)   A muro con antorcha   C caja   R reja   L palanca
    H heroe  E enemigo   P pocion   S salida (puerta o escalera)   . piso
*/

#ifndef NIVEL_H
#define NIVEL_H

#include "raylib.h"

#define MAX_PAREDES 128
#define MAX_POCIONES 8
#define MAX_TEXTO 32
#define MAX_ANTORCHAS_NIVEL 8

//De que esta hecha una pared
typedef enum TipoPared
{
    PARED_PIEDRA,
    PARED_MADERA,
    PARED_REJA, //se abre con la palanca
    PARED_PUERTA //se abre al vencer al enemigo
} TipoPared;

typedef enum TipoPiso
{
    PISO_PASTO,
    PISO_PIEDRA,
    PISO_MADERA
} TipoPiso;

typedef enum TipoSalida
{
    SALIDA_PUERTA,
    SALIDA_ESCALERA
} TipoSalida;

//Antorcha colgada en un muro: su posicion y hacia donde ve (hacia el piso libre)
typedef struct Antorcha
{
    Vector3 pos;
    Vector3 dir;
} Antorcha;

typedef struct Pared
{
    Vector3 centro;
    Vector3 tam; //ancho, alto, largo
    Color color; //tinte de la textura (WHITE = normal)
    TipoPared tipo;
    int activa; //0 = ya no esta (la reja abierta)
} Pared;

//El ataque de cada enemigo
typedef enum TipoAtaque
{
    ATAQUE_LANZA,
    ATAQUE_BALLESTA,
    ATAQUE_ORBE
} TipoAtaque;

//Un nodo de la lista: todo lo que trae el .txt de un nivel
typedef struct Nivel
{
    char id[MAX_TEXTO]; //el mismo id que en la base de datos (tutorial, nivel_1, nivel_2)
    char nombre[MAX_TEXTO];
    char enemigo[MAX_TEXTO]; //nombre del enemigo
    char cancion[MAX_TEXTO]; //que partitura usa
    TipoAtaque ataque;
    Color color_enemigo;
    int es_tutorial; //1 = antes del combate se muestra el tutorial
    int es_brujo; //1 = el enemigo usa la cara del brujo
    float tam_enemigo;

    TipoPiso piso;
    int interior; //1 = dentro del castillo (poca luz de sol)
    Vector3 sol; //de donde viene el sol
    int sol_gira; //1 = el sol da vueltas

    int ancho, largo; //en celdas
    Pared paredes[MAX_PAREDES];
    int num_paredes;

    Vector3 pos_heroe;
    Vector3 pos_enemigo;
    Vector3 pos_salida;
    Vector3 dir_salida; //hacia donde esta el piso libre (para orientar la escalera)
    TipoSalida salida;
    int tiene_salida; //el ultimo nivel no tiene: al ganar va la cinematica final
    Vector3 pos_palanca;
    int tiene_palanca;

    Antorcha antorchas[MAX_ANTORCHAS_NIVEL];
    int num_antorchas;

    Vector3 pociones[MAX_POCIONES];
    int num_pociones;

    struct Nivel *siguiente; //el que sigue al ganar (NULL = era el ultimo)
} Nivel;

Nivel *niveles_cargar(const char *archivo_lista); //lee lista.txt y regresa el primer nivel (NULL si falla)
void niveles_liberar(Nivel *primero); //libera todos los nodos
int niveles_contar(const Nivel *primero);

#endif
