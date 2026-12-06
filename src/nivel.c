#include "nivel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CARPETA_NIVELES "assets/niveles/"
#define MAX_FILAS 64
#define MAX_LINEA 256
#define ALTO_MURO 1.5f //no muy altos para que no tapen al heroe (la camara esta en diagonal)
#define ALTO_TORRE 4.0f //la fachada de la torre en el patio
#define ALTO_PUERTA 2.2f
#define ALTO_TORRE_ESQUINA 5.5f

//Quita el salto de linea del final (\n en Linux, \r\n en Windows)
static void quitar_salto(char *s)
{
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r'))
    {
        s[--n] = '\0';
    }
}

//Centro de una celda en el mundo (el mapa queda centrado en el origen)
static Vector3 celda_a_mundo(const Nivel *n, int fila, int col, float y)
{
    return (Vector3){col - n->ancho / 2.0f + 0.5f, y, fila - n->largo / 2.0f + 0.5f};
}

static void agregar_pared(Nivel *n, Vector3 centro, Vector3 tam, TipoPared tipo)
{
    if (n->num_paredes >= MAX_PAREDES) return;
    Pared *p = &n->paredes[n->num_paredes++];
    p->centro = centro;
    p->tam = tam;
    p->color = WHITE;
    p->tipo = tipo;
    p->activa = 1;
}

//Lee una linea "clave=valor" del encabezado
static void leer_clave(Nivel *n, const char *clave, const char *valor)
{
    if (strcmp(clave, "id") == 0) snprintf(n->id, MAX_TEXTO, "%s", valor);
    else if (strcmp(clave, "nombre") == 0) snprintf(n->nombre, MAX_TEXTO, "%s", valor);
    else if (strcmp(clave, "enemigo") == 0) snprintf(n->enemigo, MAX_TEXTO, "%s", valor);
    else if (strcmp(clave, "cancion") == 0) snprintf(n->cancion, MAX_TEXTO, "%s", valor);
    else if (strcmp(clave, "tutorial") == 0) n->es_tutorial = atoi(valor);
    else if (strcmp(clave, "brujo") == 0) n->es_brujo = atoi(valor);
    else if (strcmp(clave, "tam_enemigo") == 0) n->tam_enemigo = (float)atof(valor);
    else if (strcmp(clave, "interior") == 0) n->interior = atoi(valor);
    else if (strcmp(clave, "sol_gira") == 0) n->sol_gira = atoi(valor);
    else if (strcmp(clave, "sol") == 0) sscanf(valor, "%f,%f,%f", &n->sol.x, &n->sol.y, &n->sol.z);
    else if (strcmp(clave, "piso") == 0)
    {
        if (strcmp(valor, "piedra") == 0) n->piso = PISO_PIEDRA;
        else if (strcmp(valor, "madera") == 0) n->piso = PISO_MADERA;
        else n->piso = PISO_PASTO;
    }
    else if (strcmp(clave, "salida") == 0) n->salida = (strcmp(valor, "escalera") == 0) ? SALIDA_ESCALERA : SALIDA_PUERTA;
    else if (strcmp(clave, "ataque") == 0)
    {
        if (strcmp(valor, "ballesta") == 0) n->ataque = ATAQUE_BALLESTA;
        else if (strcmp(valor, "orbe") == 0) n->ataque = ATAQUE_ORBE;
        else n->ataque = ATAQUE_LANZA;
    }
    else if (strcmp(clave, "color") == 0)
    {
        int r = 255, g = 255, b = 255;
        sscanf(valor, "%d,%d,%d", &r, &g, &b);
        n->color_enemigo = (Color){(unsigned char)r, (unsigned char)g, (unsigned char)b, 255};
    }
}

//1 si en (f, c) hay muro (fuera del mapa tambien cuenta como muro)
static int es_muro(char filas[][MAX_LINEA], int num_filas, int f, int c)
{
    if (f < 0 || f >= num_filas || c < 0 || c >= (int)strlen(filas[f])) return 1;
    char l = filas[f][c];
    return l == '#' || l == 'T' || l == 'A' || l == 'D' || l == 'Q';
}

//Direccion hacia el primer vecino que no es muro (abajo, arriba, derecha, izquierda)
static Vector3 hacia_el_piso(char filas[][MAX_LINEA], int num_filas, int f, int c)
{
    int df[4] = {1, -1, 0, 0};
    int dc[4] = {0, 0, 1, -1};
    for (int k = 0; k < 4; k++)
    {
        if (!es_muro(filas, num_filas, f + df[k], c + dc[k])) return (Vector3){(float)dc[k], 0.0f, (float)df[k]};
    }
    return (Vector3){0.0f, 0.0f, 1.0f};
}

//Convierte las letras del mapa en paredes, enemigo, pociones, etc.
static void leer_mapa(Nivel *n, char filas[][MAX_LINEA], int num_filas)
{
    n->largo = num_filas;
    n->ancho = 0;
    for (int f = 0; f < num_filas; f++)
    {
        int largo = (int)strlen(filas[f]);
        if (largo > n->ancho) n->ancho = largo;
    }

    for (int f = 0; f < num_filas; f++)
    {
        int largo = (int)strlen(filas[f]);
        for (int c = 0; c < largo; c++)
        {
            char letra = filas[f][c];

            if (letra == '#' || letra == 'T')
            {
                //Los muros seguidos (de la misma letra) en una fila se juntan en una sola caja larga
                float alto = (letra == 'T') ? ALTO_TORRE : ALTO_MURO;
                if (letra == 'T') n->tiene_castillo = 1;
                int fin = c;
                while (fin + 1 < largo && filas[f][fin + 1] == letra) fin++;
                Vector3 a = celda_a_mundo(n, f, c, alto / 2);
                Vector3 b = celda_a_mundo(n, f, fin, alto / 2);
                agregar_pared(n, (Vector3){(a.x + b.x) / 2, alto / 2, a.z}, (Vector3){(float)(fin - c + 1), alto, 1.0f}, PARED_PIEDRA);
                c = fin;
            }
            else if (letra == 'C') agregar_pared(n, celda_a_mundo(n, f, c, 0.5f), (Vector3){0.8f, 1.0f, 0.8f}, PARED_MACETA);
            else if (letra == 'Y') agregar_pared(n, celda_a_mundo(n, f, c, 1.0f), (Vector3){0.6f, 2.0f, 0.6f}, PARED_ARBOL);
            else if (letra == 'K') agregar_pared(n, celda_a_mundo(n, f, c, ALTO_MURO / 2), (Vector3){0.8f, ALTO_MURO, 0.8f}, PARED_COLUMNA);
            else if (letra == 'Q') agregar_pared(n, celda_a_mundo(n, f, c, ALTO_TORRE_ESQUINA / 2), (Vector3){1.0f, ALTO_TORRE_ESQUINA, 1.0f}, PARED_TORRE);
            else if (letra == '=' && n->num_alfombra < MAX_ALFOMBRA) n->alfombra[n->num_alfombra++] = celda_a_mundo(n, f, c, 0.0f);
            else if (letra == 'D')
            {
                //Muro con estandarte. Si esta junto a la torre es igual de alto que ella
                int en_torre = (c > 0 && filas[f][c - 1] == 'T') || (c + 1 < largo && filas[f][c + 1] == 'T');
                float alto = en_torre ? ALTO_TORRE : ALTO_MURO;
                agregar_pared(n, celda_a_mundo(n, f, c, alto / 2), (Vector3){1.0f, alto, 1.0f}, PARED_PIEDRA);
                if (n->num_estandartes < MAX_ESTANDARTES)
                {
                    Vector3 dir = hacia_el_piso(filas, num_filas, f, c);
                    Vector3 centro = celda_a_mundo(n, f, c, alto - 0.1f); //el estandarte cuelga desde arriba del muro
                    EnMuro *e = &n->estandartes[n->num_estandartes++];
                    e->dir = dir;
                    e->pos = (Vector3){centro.x + dir.x * 0.52f, centro.y, centro.z + dir.z * 0.52f};
                }
            }
            else if (letra == 'R') agregar_pared(n, celda_a_mundo(n, f, c, 1.0f), (Vector3){1.0f, 2.0f, 1.0f}, PARED_REJA);
            else if (letra == 'A')
            {
                //Un muro normal con una antorcha colgada del lado donde hay piso
                agregar_pared(n, celda_a_mundo(n, f, c, ALTO_MURO / 2), (Vector3){1.0f, ALTO_MURO, 1.0f}, PARED_PIEDRA);
                if (n->num_antorchas < MAX_ANTORCHAS_NIVEL)
                {
                    Vector3 dir = hacia_el_piso(filas, num_filas, f, c);
                    Vector3 centro = celda_a_mundo(n, f, c, 1.15f);
                    EnMuro *a = &n->antorchas[n->num_antorchas++];
                    a->dir = dir;
                    a->pos = (Vector3){centro.x + dir.x * 0.62f, centro.y, centro.z + dir.z * 0.62f}; //pegada a la cara del muro
                }
            }
            else if (letra == 'L')
            {
                n->tiene_palanca = 1;
                n->pos_palanca = celda_a_mundo(n, f, c, 0.0f);
            }
            else if (letra == 'H') n->pos_heroe = celda_a_mundo(n, f, c, 0.5f);
            else if (letra == 'E') n->pos_enemigo = celda_a_mundo(n, f, c, n->tam_enemigo / 2);
            else if (letra == 'S')
            {
                n->tiene_salida = 1;
                n->pos_salida = celda_a_mundo(n, f, c, 0.0f);
                n->dir_salida = hacia_el_piso(filas, num_filas, f, c);
                if (n->salida == SALIDA_PUERTA)
                {
                    //La puerta tapa la celda hasta vencer al enemigo
                    agregar_pared(n, celda_a_mundo(n, f, c, ALTO_PUERTA / 2), (Vector3){1.0f, ALTO_PUERTA, 1.0f}, PARED_PUERTA);

                    //Si esta en la torre, arriba de la puerta va un pedazo de muro hasta la altura de la torre
                    int en_torre = (c > 0 && filas[f][c - 1] == 'T') || (c + 1 < largo && filas[f][c + 1] == 'T');
                    if (en_torre)
                    {
                        float alto = ALTO_TORRE - ALTO_PUERTA;
                        agregar_pared(n, celda_a_mundo(n, f, c, ALTO_PUERTA + alto / 2), (Vector3){1.0f, alto, 1.0f}, PARED_PIEDRA);
                    }
                }
            }
            else if (letra == 'P' && n->num_pociones < MAX_POCIONES)
            {
                n->pociones[n->num_pociones++] = celda_a_mundo(n, f, c, 0.0f);
            }
        }
    }
}

//Lee un nivel de su .txt y crea su nodo (con malloc). Regresa NULL si no existe el archivo
static Nivel *leer_nivel(const char *ruta)
{
    FILE *archivo = fopen(ruta, "r");
    if (archivo == NULL)
    {
        printf("No se encontro el nivel: %s\n", ruta);
        return NULL;
    }

    Nivel *n = (Nivel *)calloc(1, sizeof(Nivel)); //calloc deja todo en 0 (y siguiente en NULL)
    if (n == NULL)
    {
        fclose(archivo);
        return NULL;
    }
    n->color_enemigo = (Color){60, 70, 140, 255};
    n->tam_enemigo = 1.2f;
    n->sol = (Vector3){0.2f, 1.0f, 0.5f};

    static char filas[MAX_FILAS][MAX_LINEA]; //static para no ocupar 16 KB de la pila en cada llamada
    int num_filas = 0;
    char linea[MAX_LINEA];

    while (fgets(linea, MAX_LINEA, archivo) != NULL)
    {
        quitar_salto(linea);
        char *igual = strchr(linea, '=');

        if (igual != NULL && num_filas == 0) //antes del mapa: encabezado clave=valor
        {
            *igual = '\0'; //parte la linea en dos: linea es la clave, igual + 1 es el valor
            leer_clave(n, linea, igual + 1);
        }
        else if (linea[0] != '\0' && num_filas < MAX_FILAS)
        {
            snprintf(filas[num_filas++], MAX_LINEA, "%s", linea);
        }
    }
    fclose(archivo);

    leer_mapa(n, filas, num_filas);
    printf("Nivel cargado: %s (%dx%d, %d paredes, %d pociones)\n", n->nombre, n->ancho, n->largo, n->num_paredes, n->num_pociones);
    return n;
}

Nivel *niveles_cargar(const char *archivo_lista)
{
    FILE *lista = fopen(archivo_lista, "r");
    if (lista == NULL)
    {
        printf("No se encontro la lista de niveles: %s\n", archivo_lista);
        return NULL;
    }

    Nivel *primero = NULL;
    Nivel *ultimo = NULL;
    char linea[MAX_LINEA];

    while (fgets(linea, MAX_LINEA, lista) != NULL)
    {
        quitar_salto(linea);
        if (linea[0] == '\0') continue;

        char ruta[MAX_LINEA + 32];
        snprintf(ruta, sizeof(ruta), "%s%s", CARPETA_NIVELES, linea);
        Nivel *nuevo = leer_nivel(ruta);
        if (nuevo == NULL) continue;

        //Insertar al final para que queden en el orden de lista.txt
        if (primero == NULL) primero = nuevo;
        else ultimo->siguiente = nuevo;
        ultimo = nuevo;
    }
    fclose(lista);
    return primero;
}

void niveles_liberar(Nivel *primero)
{
    while (primero != NULL)
    {
        Nivel *siguiente = primero->siguiente; //se guarda antes del free, despues ya no se puede leer
        free(primero);
        primero = siguiente;
    }
}

int niveles_contar(const Nivel *primero)
{
    int total = 0;
    for (const Nivel *n = primero; n != NULL; n = n->siguiente) total++;
    return total;
}
