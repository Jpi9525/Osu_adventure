//Fuentes del juego
#ifndef TEXTO_H
#define TEXTO_H

#include "raylib.h"

void texto_cargar(void); //despues de InitWindow
void texto_descargar(void);
void texto_dibujar(const char *texto, int x, int y, int tam, Color color);
int texto_medir(const char *texto, int tam); //ancho en pixeles

#endif
