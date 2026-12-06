/*
    El rostro del villano como un GRAFO (lo mismo que hicimos en GLUT, ahora en raylib)

    - Nodos: los 76 puntos del rostro, cada uno con su id, su nombre y sus coordenadas
    - Aristas: matriz de adyacencia (1 si dos puntos estan unidos, 0 si no)
    - Malla: los triangulos de Delaunay que salen de esos puntos

    El grafo (los puntos base, las aristas y los triangulos) es uno solo y lo comparten todos los rostros.
    Lo que cambia entre un rostro y otro es su expresion y su textura. Por eso hay un struct Rostro:
    el brujo tiene uno y la mascara del heroe tiene otro, pero los dos usan el mismo grafo
*/

#ifndef ROSTRO_H
#define ROSTRO_H

#include "raylib.h"

#define N_VERTICES 76 //numero de vertices del rostro

typedef enum Expresion
{
    EXPRESION_SERIA,
    EXPRESION_FELIZ,
    EXPRESION_ENOJADA,
    EXPRESION_TRISTE
} Expresion;

//Un rostro en particular: sus posiciones actuales, a donde se esta moviendo y como se ve
typedef struct Rostro
{
    Vector3 actual[N_VERTICES]; //lo que se dibuja ahorita
    Vector3 objetivo[N_VERTICES]; //la expresion a la que se esta moviendo (se acerca poco a poco)
    Expresion expresion;
    int es_mascara; //1 = la mascara del heroe (morada con grietas), 0 = la cara del brujo
    Texture2D textura; //textura procedural (se genera con codigo)
    RenderTexture2D lienzo; //aqui se dibuja el rostro en 3D para luego pegarlo en el retrato
} Rostro;

void rostro_iniciar_grafo(void); //construye el grafo una sola vez (profundidad, Delaunay y aristas)
void rostro_imprimir_resumen(void); //muestra en consola cuantos vertices, aristas y triangulos tiene

void rostro_crear(Rostro *r, int es_mascara); //genera su textura y su lienzo (despues de InitWindow)
void rostro_destruir(Rostro *r); //libera la textura y el lienzo
void rostro_poner_expresion(Rostro *r, Expresion e); //cambia la expresion objetivo
void rostro_actualizar(Rostro *r, float dt); //acerca los puntos actuales a los de la expresion
void rostro_dibujar_3d(Rostro *r); //dibuja la cabeza y la malla con la matriz actual (sirve para el caballero del mapa)
void rostro_dibujar_en_lienzo(Rostro *r, float giro); //dibuja el rostro en 3D dentro de su lienzo

#endif
