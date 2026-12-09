/*
    Partituras: las notas que hay que picar en cada cancion

    Cada partitura se lee de assets/partituras/<nombre>.txt (la genera tools/generar_canciones.py
    a partir de la misma lista de notas que la cancion, por eso caen exacto en la musica).
    Las notas se guardan en un ARREGLO de structs: se recorren en orden con un indice (nota_actual)
    y se sabe cuantas son al leer el archivo
*/

#ifndef PARTITURA_H
#define PARTITURA_H

#include "raylib.h"

#define MAX_PARTITURAS 8
#define MAX_RUTA 256

//Una nota: en que beat cae y donde aparece
typedef struct NotaPartitura
{
    float beat;
    Vector2 pos;
} NotaPartitura;

//La partitura de una cancion: sus notas y su musica
typedef struct Partitura
{
    char nombre[32]; //tutorial, nivel1, nivel2
    NotaPartitura *notas; //arreglo creado con malloc del tamano exacto
    int num_notas;
    float bpm; //beats por minuto
    float desfase; //segundo donde cae el beat 0
    char archivo_musica[MAX_RUTA];
} Partitura;

const Partitura *partitura_de(const char *nombre); //la busca entre las ya leidas o la lee de su .txt
int partitura_leer(Partitura *p, const char *ruta); //lee cualquier .txt (el modo libre lee los mapa.txt de canciones/)
void partitura_liberar(Partitura *p); //libera una que se leyo con partitura_leer
void partituras_liberar(void);

#endif
