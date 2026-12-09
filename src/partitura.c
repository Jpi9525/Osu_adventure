#include "partitura.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CARPETA_PARTITURAS "assets/partituras/"
#define MAX_LINEA 128

//Las partituras ya leidas (cada una se lee una sola vez)
static Partitura partituras[MAX_PARTITURAS];
static int num_partituras = 0;

//Si no se encuentra el archivo, se usa esta (sin notas): el combate dura lo que dure la cancion
static Partitura vacia = {"vacia", NULL, 0, 120.0f, 0.0f, ""};

//Lee el .txt: primero bpm=, desfase= y musica=; luego un renglon por nota: beat x y
int partitura_leer(Partitura *p, const char *ruta)
{
    FILE *archivo = fopen(ruta, "r");
    if (archivo == NULL)
    {
        printf("No se encontro la partitura: %s\n", ruta);
        return 0;
    }

    //Primera vuelta: contar las notas para pedir el arreglo del tamano exacto
    char linea[MAX_LINEA];
    int total = 0;
    while (fgets(linea, MAX_LINEA, archivo) != NULL)
    {
        float b, x, y;
        if (strchr(linea, '=') == NULL && sscanf(linea, "%f %f %f", &b, &x, &y) == 3) total++;
    }

    memset(p, 0, sizeof(Partitura));
    p->bpm = 120.0f;
    p->notas = (NotaPartitura *)malloc(sizeof(NotaPartitura) * (total > 0 ? total : 1));
    if (p->notas == NULL)
    {
        fclose(archivo);
        return 0;
    }

    //Segunda vuelta: leer de verdad
    rewind(archivo);
    while (fgets(linea, MAX_LINEA, archivo) != NULL)
    {
        linea[strcspn(linea, "\r\n")] = '\0'; //quita el salto de linea
        char *igual = strchr(linea, '=');
        if (igual != NULL)
        {
            *igual = '\0';
            if (strcmp(linea, "bpm") == 0) p->bpm = (float)atof(igual + 1);
            else if (strcmp(linea, "desfase") == 0) p->desfase = (float)atof(igual + 1);
            else if (strcmp(linea, "musica") == 0) snprintf(p->archivo_musica, MAX_RUTA, "%s", igual + 1);
            continue;
        }

        NotaPartitura n;
        if (sscanf(linea, "%f %f %f", &n.beat, &n.pos.x, &n.pos.y) == 3 && p->num_notas < total)
        {
            p->notas[p->num_notas++] = n;
        }
    }
    fclose(archivo);
    printf("Partitura %s: %d notas, %.0f bpm\n", ruta, p->num_notas, p->bpm);
    return 1;
}

//Las del modo historia estan en assets/partituras/<nombre>.txt
static int leer_partitura(Partitura *p, const char *nombre)
{
    char ruta[MAX_RUTA];
    snprintf(ruta, sizeof(ruta), "%s%s.txt", CARPETA_PARTITURAS, nombre);
    if (!partitura_leer(p, ruta)) return 0;
    snprintf(p->nombre, sizeof(p->nombre), "%s", nombre);
    return 1;
}

const Partitura *partitura_de(const char *nombre)
{
    for (int i = 0; i < num_partituras; i++)
    {
        if (strcmp(partituras[i].nombre, nombre) == 0) return &partituras[i];
    }

    if (num_partituras < MAX_PARTITURAS && leer_partitura(&partituras[num_partituras], nombre))
    {
        return &partituras[num_partituras++];
    }
    return &vacia;
}

void partitura_liberar(Partitura *p)
{
    free(p->notas);
    p->notas = NULL;
    p->num_notas = 0;
}

void partituras_liberar(void)
{
    for (int i = 0; i < num_partituras; i++)
    {
        free(partituras[i].notas);
    }
    num_partituras = 0;
}
