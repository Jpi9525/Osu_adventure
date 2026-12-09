/*
    El ritmo: lo que tienen igual el combate de la historia y el modo libre
    El reloj de la cancion, las notas de la partitura, calificar cada nota (perfecto, bien o fallo),
    el puntaje, la precision, la calificacion y dibujar las notas con su anillo
    Las notas de las partituras estan en el area de ritmo del combate (AREA_MAPA); cada quien dice donde se dibujan
*/
#ifndef RITMO_H
#define RITMO_H

#include "raylib.h"
#include "partitura.h"

#define TIEMPO_APARICION 1.0f //segundos antes del golpe en que aparece la nota
#define VENTANA_PERFECTO 0.08f //error maximo para perfecto
#define VENTANA_BIEN 0.18f //error maximo para bien
#define DURACION_JUICIO 0.6f //cuanto se ve el texto PERFECTO/BIEN/FALLO
#define AREA_MAPA (Rectangle){555, 175, 550, 370} //donde estan las coordenadas de las notas (igual que en la base de datos)

typedef struct Ritmo
{
    const Partitura *partitura;
    float tiempo; //el reloj: los segundos de la cancion
    int nota_actual; //la siguiente que hay que picar
    int perfectos, buenos, fallos;
    int combo, max_combo;
    float radio; //de cada nota
    Rectangle destino; //donde se dibuja el AREA_MAPA
    const char *juicio_texto; //el ultimo PERFECTO/BIEN/FALLO
    Color juicio_color;
    Vector2 juicio_pos;
    float juicio_inicio;
} Ritmo;

void ritmo_iniciar(Ritmo *r, const Partitura *p, float radio, Rectangle destino);
float ritmo_tiempo_nota(const Ritmo *r, int n); //segundo en que hay que picar la nota n
Vector2 ritmo_posicion(const Ritmo *r, int n); //donde se dibuja la nota n
float ritmo_ultima(const Ritmo *r); //segundo de la ultima nota
int ritmo_clic(Ritmo *r); //-1 = no califico nada; 0 perfecto, 1 bien, 2 fallo
int ritmo_perdida(Ritmo *r); //1 = la nota actual ya paso sin clic (cuenta como fallo)
int ritmo_puntaje(const Ritmo *r); //perfecto 300, bien 100, fallo 0
float ritmo_precision(const Ritmo *r); //puntaje / puntaje maximo * 100
const char *ritmo_calificacion(float precision); //S, A, B, C o D
void ritmo_dibujar(const Ritmo *r); //las notas visibles y el ultimo juicio

#endif
