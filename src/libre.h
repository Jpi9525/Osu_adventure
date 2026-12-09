/*
    Modo libre: un osu en chiquito con los mapas que se descargan de la pagina (rama bda)
    Cada mapa es una carpeta dentro de canciones/ con su mapa.txt y su cancion.ogg (como viene en el zip)
    Tiene 3 pantallas: la lista de canciones, la cancion (toda la pantalla para las notas) y el resultado
*/
#ifndef LIBRE_H
#define LIBRE_H

void libre_empezar(const char *jugador); //lee la carpeta canciones/ y muestra la lista
int libre_actualizar(float dt); //regresa 1 cuando se sale al menu
void libre_dibujar(void);
void libre_terminar(void); //libera la cancion y la partitura

#endif
