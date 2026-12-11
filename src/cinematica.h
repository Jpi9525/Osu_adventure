//Cinematicas tipo comic
#ifndef CINEMATICA_H
#define CINEMATICA_H

#include "raylib.h"
#include "rostro.h"

void cinematica_cargar(Rostro *heroe, Rostro *brujo); //despues de InitWindow
void cinematica_descargar(void);
void cinematica_empezar(int final); //0 = la del inicio, 1 = la del final
int cinematica_actualizar(float dt); //regresa 1 cuando ya termino
void cinematica_dibujar(void);

#endif
