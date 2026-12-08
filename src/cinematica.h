/*
    Cinematicas como comic: paginas de 4 cuadros que van apareciendo uno por uno
    Cada cuadro es una escena 3D chiquita que se dibuja en su propia textura (render a textura)
    con su propia camara y sus propias luces, y abajo de ella su texto
*/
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
