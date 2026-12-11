//Partituras de las canciones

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
int partitura_leer(Partitura *p, const char *ruta); //lee cualquier .txt
void partitura_liberar(Partitura *p); //libera una que se leyo con partitura_leer
void partituras_liberar(void);

#endif
