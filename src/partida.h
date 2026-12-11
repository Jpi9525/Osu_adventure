//La partida y su JSON

#ifndef PARTIDA_H
#define PARTIDA_H

#define MIN_NOMBRE_JUGADOR 3 //igual que el usuario en la base de datos
#define MAX_NOMBRE_JUGADOR 20
#define MAX_NIVELES_PARTIDA 6 //igual que maxItems del arreglo niveles en la base de datos
#define CARPETA_PARTIDAS "partidas"

//Lo que paso en un nivel
typedef struct ResultadoNivel
{
    char nivel_id[48]; //tutorial, nivel_1, nivel_2 (el _id de la coleccion niveles)
    int perfectos, buenos, fallos;
    int puntaje;
    float precision;
    char calificacion[2]; //S, A, B, C o D
    float tiempo_seg; //desde que entro al nivel hasta que termino el combate
    int completado; //1 = vencio al enemigo
} ResultadoNivel;

void partida_iniciar(const char *nombre_jugador); //partida nueva: borra los resultados
void partida_agregar_nivel(ResultadoNivel r);
int partida_puntaje_total(void);
const char *partida_exportar(int gano, float duracion_seg); //escribe el JSON y regresa su ruta (NULL si fallo)
const char *partida_exportar_libre(const char *mapa_id, int gano, float duracion_seg, int perfectos, int buenos, int fallos); //JSON del modo libre

#endif
