#include "partida.h"
#include "raylib.h" //MakeDirectory y DirectoryExists
#include <stdio.h>
#include <string.h>
#include <time.h>

static char jugador[MAX_NOMBRE_JUGADOR + 1];
static ResultadoNivel niveles[MAX_NIVELES_PARTIDA]; //arreglo fijo: el modo historia tiene pocos niveles
static int num_niveles = 0;
static char ruta_guardada[128];

void partida_iniciar(const char *nombre_jugador)
{
    snprintf(jugador, sizeof(jugador), "%s", nombre_jugador);
    num_niveles = 0;
}

void partida_agregar_nivel(ResultadoNivel r)
{
    if (num_niveles < MAX_NIVELES_PARTIDA) niveles[num_niveles++] = r;
}

int partida_puntaje_total(void)
{
    int total = 0;
    for (int i = 0; i < num_niveles; i++) total += niveles[i].puntaje;
    return total;
}

//Precision de toda la partida con la misma formula del juego: puntaje / (notas * 300) * 100
static float precision_total(void)
{
    int notas = 0;
    for (int i = 0; i < num_niveles; i++) notas += niveles[i].perfectos + niveles[i].buenos + niveles[i].fallos;
    if (notas == 0) return 0.0f;
    return partida_puntaje_total() * 100.0f / (notas * 300.0f);
}

//Crea partidas/partida_<jugador>_<fecha>.json y escribe el inicio del JSON (jugador, fecha y modo)
static FILE *empezar_json(const char *modo)
{
    if (!DirectoryExists(CARPETA_PARTIDAS)) MakeDirectory(CARPETA_PARTIDAS);

    //La fecha: una para el nombre del archivo y otra en formato ISO para el JSON (MongoDB la convierte a Date)
    time_t ahora = time(NULL);
    struct tm *t = localtime(&ahora);
    char fecha_archivo[32], fecha_iso[32];
    strftime(fecha_archivo, sizeof(fecha_archivo), "%Y%m%d_%H%M%S", t);
    strftime(fecha_iso, sizeof(fecha_iso), "%Y-%m-%dT%H:%M:%S", t);

    snprintf(ruta_guardada, sizeof(ruta_guardada), "%s/partida_%s_%s.json", CARPETA_PARTIDAS, jugador, fecha_archivo);
    FILE *f = fopen(ruta_guardada, "w");
    if (f == NULL)
    {
        printf("No se pudo guardar la partida en %s\n", ruta_guardada);
        return NULL;
    }

    //El nombre no necesita escaparse: en la pantalla del nombre solo se aceptan letras, numeros y _
    fprintf(f, "{\n");
    fprintf(f, "  \"jugador\": \"%s\",\n", jugador);
    fprintf(f, "  \"fecha\": \"%s\",\n", fecha_iso);
    fprintf(f, "  \"modo\": \"%s\",\n", modo);
    return f;
}

const char *partida_exportar(int gano, float duracion_seg)
{
    if (num_niveles == 0) return NULL;
    FILE *f = empezar_json("historia");
    if (f == NULL) return NULL;
    fprintf(f, "  \"resultado\": \"%s\",\n", gano ? "victoria" : "derrota");
    fprintf(f, "  \"duracion_seg\": %.2f,\n", duracion_seg);
    fprintf(f, "  \"puntaje_total\": %d,\n", partida_puntaje_total());
    fprintf(f, "  \"precision\": %.2f,\n", precision_total());
    fprintf(f, "  \"niveles\": [\n");
    for (int i = 0; i < num_niveles; i++)
    {
        ResultadoNivel *r = &niveles[i];
        fprintf(f, "    {\"nivel_id\": \"%s\", \"perfectos\": %d, \"buenos\": %d, \"fallos\": %d, ", r->nivel_id, r->perfectos, r->buenos, r->fallos);
        fprintf(f, "\"puntaje\": %d, \"precision\": %.2f, \"calificacion\": \"%s\", ", r->puntaje, r->precision, r->calificacion);
        fprintf(f, "\"tiempo_seg\": %.2f, \"completado\": %s}%s\n", r->tiempo_seg, r->completado ? "true" : "false", i + 1 < num_niveles ? "," : "");
    }
    fprintf(f, "  ]\n");
    fprintf(f, "}\n");
    fclose(f);

    printf("Partida guardada: %s\n", ruta_guardada);
    return ruta_guardada;
}

//Modo libre: un mapa de la pagina (mapa_id) y los contadores de toda la cancion
const char *partida_exportar_libre(const char *mapa_id, int gano, float duracion_seg, int perfectos, int buenos, int fallos)
{
    FILE *f = empezar_json("libre");
    if (f == NULL) return NULL;
    fprintf(f, "  \"mapa_id\": \"%s\",\n", mapa_id);
    fprintf(f, "  \"resultado\": \"%s\",\n", gano ? "victoria" : "derrota");
    fprintf(f, "  \"duracion_seg\": %.2f,\n", duracion_seg);
    fprintf(f, "  \"perfectos\": %d,\n", perfectos);
    fprintf(f, "  \"buenos\": %d,\n", buenos);
    fprintf(f, "  \"fallos\": %d\n", fallos);
    fprintf(f, "}\n");
    fclose(f);
    printf("Partida guardada: %s\n", ruta_guardada);
    return ruta_guardada;
}
