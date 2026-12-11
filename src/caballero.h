//El caballero del mapa

#ifndef CABALLERO_H
#define CABALLERO_H

#include "raylib.h"
#include "rostro.h" //la cara del caballero es la mascara

//Lo que necesita la animacion del caballero entre un frame y otro
typedef struct AnimCaballero
{
    float giro; //hacia donde mira (grados alrededor del eje Y, 0 = hacia +Z)
    float fase; //avanza mientras camina, con ella se mueven brazos y piernas
    float caminar; //0 = quieto, 1 = caminando
    float tiempo; //tiempo total, para la respiracion y la capa
} AnimCaballero;

void caballero_cargar(void); //genera las texturas (despues de InitWindow)
void caballero_descargar(void);
void caballero_reiniciar(AnimCaballero *a); //lo pone quieto y mirando a la camara
void caballero_animar(AnimCaballero *a, float mov_x, float mov_z, float dt); //mov = direccion en el mundo (0,0 = quieto)
void caballero_dibujar(const AnimCaballero *a, Vector3 pies, Rostro *mascara); //pies = punto en el piso debajo de el

#endif
