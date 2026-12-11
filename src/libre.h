//Modo libre
#ifndef LIBRE_H
#define LIBRE_H

void libre_empezar(const char *jugador); //lee la carpeta canciones/ y muestra la lista
int libre_actualizar(float dt); //regresa 1 cuando se sale al menu
void libre_dibujar(void);
void libre_terminar(void); //libera la cancion y la partitura

#endif
