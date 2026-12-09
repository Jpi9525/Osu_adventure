#include "libre.h"
#include "raylib.h"
#include "partitura.h"
#include "partida.h"
#include "cuenta.h"
#include "texto.h"
#include "ritmo.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CARPETA_CANCIONES "canciones"
#define MAX_MAPAS 32
#define FILAS_VISIBLES 7

#define RADIO_NOTA 50.0f

#define COLOR_FONDO (Color){35, 20, 45, 255}

//Un mapa de la carpeta canciones/ (lo que dice el principio de su mapa.txt)
typedef struct MapaLibre
{
    char archivo[MAX_RUTA]; //el .txt de la partitura
    char carpeta[MAX_RUTA]; //donde esta su cancion (vacia en las del juego)
    int del_juego; //1 = una de las 3 canciones de la historia
    char mapa_id[32];
    char titulo[64];
    char artista[64];
    char dificultad[16];
    float bpm;
    int num_notas;
} MapaLibre;

typedef enum {FASE_LISTA, FASE_JUGANDO, FASE_RESULTADO} Fase;

static MapaLibre mapas[MAX_MAPAS];
static int num_mapas = 0;
static int elegido = 0;
static Fase fase = FASE_LISTA;
static char jugador[MAX_NOMBRE_JUGADOR + 1];

//La cancion que se esta jugando
static Partitura partitura;
static int partitura_cargada = 0;
static Music musica;
static int musica_cargada = 0;
static Ritmo ritmo; //reloj, notas, contadores y juicio (ritmo.c)
static int pausa;
static float vida; //de 0 a 1
static int gano;
static char mensaje_subida[256];


// 1.- LISTA DE CANCIONES
//Lee lo de arriba del mapa.txt (clave=valor) y cuenta las notas
static int leer_mapa(MapaLibre *m, const char *ruta, const char *carpeta)
{
    FILE *f = fopen(ruta, "r");
    if (f == NULL) return 0;

    memset(m, 0, sizeof(MapaLibre));
    snprintf(m->archivo, sizeof(m->archivo), "%s", ruta);
    snprintf(m->carpeta, sizeof(m->carpeta), "%s", carpeta);
    snprintf(m->titulo, sizeof(m->titulo), "%s", GetFileName(carpeta)); //si no trae titulo, el de la carpeta
    char linea[256];
    while (fgets(linea, sizeof(linea), f) != NULL)
    {
        linea[strcspn(linea, "\r\n")] = '\0';
        char *igual = strchr(linea, '=');
        if (igual == NULL)
        {
            float b, x, y;
            if (sscanf(linea, "%f %f %f", &b, &x, &y) == 3) m->num_notas++;
            continue;
        }
        *igual = '\0';
        const char *valor = igual + 1;
        if (strcmp(linea, "mapa_id") == 0) snprintf(m->mapa_id, sizeof(m->mapa_id), "%s", valor);
        else if (strcmp(linea, "titulo") == 0) snprintf(m->titulo, sizeof(m->titulo), "%s", valor);
        else if (strcmp(linea, "artista") == 0) snprintf(m->artista, sizeof(m->artista), "%s", valor);
        else if (strcmp(linea, "dificultad") == 0) snprintf(m->dificultad, sizeof(m->dificultad), "%s", valor);
        else if (strcmp(linea, "bpm") == 0) sscanf(valor, "%f", &m->bpm);
    }
    fclose(f);
    return m->num_notas > 0;
}

//Las 3 canciones de la historia siempre estan (no cuentan para el ranking de la pagina)
static const char *DEL_JUEGO[3][4] = {
    {"tutorial", "Himno a la alegria", "Beethoven", "facil"},
    {"nivel1", "En la gruta del rey de la montana", "Grieg", "normal"},
    {"nivel2", "Tocata y fuga en re menor", "Bach", "dificil"}
};

//Primero las del juego y luego cada carpeta de canciones/ que tenga un mapa.txt
static void buscar_mapas(void)
{
    num_mapas = 0;
    char ruta[MAX_RUTA];
    for (int i = 0; i < 3; i++)
    {
        snprintf(ruta, sizeof(ruta), "assets/partituras/%s.txt", DEL_JUEGO[i][0]);
        MapaLibre *m = &mapas[num_mapas];
        if (!leer_mapa(m, ruta, "")) continue;
        snprintf(m->titulo, sizeof(m->titulo), "%s", DEL_JUEGO[i][1]);
        snprintf(m->artista, sizeof(m->artista), "%s", DEL_JUEGO[i][2]);
        snprintf(m->dificultad, sizeof(m->dificultad), "%s", DEL_JUEGO[i][3]);
        m->del_juego = 1;
        num_mapas++;
    }

    if (!DirectoryExists(CARPETA_CANCIONES)) MakeDirectory(CARPETA_CANCIONES);
    FilePathList lista = LoadDirectoryFiles(CARPETA_CANCIONES);
    for (unsigned int i = 0; i < lista.count && num_mapas < MAX_MAPAS; i++)
    {
        snprintf(ruta, sizeof(ruta), "%s/mapa.txt", lista.paths[i]);
        if (!IsPathFile(lista.paths[i]) && leer_mapa(&mapas[num_mapas], ruta, lista.paths[i])) num_mapas++;
    }
    UnloadDirectoryFiles(lista);
}

void libre_empezar(const char *nombre)
{
    snprintf(jugador, sizeof(jugador), "%s", nombre);
    buscar_mapas();
    elegido = 0;
    fase = FASE_LISTA;
}


// 2.- LA CANCION
static void soltar_cancion(void)
{
    if (musica_cargada)
    {
        StopMusicStream(musica);
        UnloadMusicStream(musica);
        musica_cargada = 0;
    }
    if (partitura_cargada)
    {
        partitura_liberar(&partitura);
        partitura_cargada = 0;
    }
}

static void empezar_cancion(const MapaLibre *m)
{
    partitura_cargada = partitura_leer(&partitura, m->archivo);
    if (!partitura_cargada) return;

    //Las del juego ya traen la ruta completa; en el zip la musica viene junto al mapa.txt (musica=cancion.ogg)
    char ruta[MAX_RUTA];
    if (m->del_juego) snprintf(ruta, sizeof(ruta), "%s", partitura.archivo_musica);
    else snprintf(ruta, sizeof(ruta), "%s/%s", m->carpeta, GetFileName(partitura.archivo_musica));
    musica = LoadMusicStream(ruta);
    musica_cargada = IsAudioDeviceReady() && IsMusicValid(musica);
    if (!musica_cargada && IsMusicValid(musica)) UnloadMusicStream(musica); //sin bocinas se libera de una vez
    if (musica_cargada)
    {
        musica.looping = false;
        PlayMusicStream(musica);
    }

    //Las notas se estiran a casi toda la pantalla
    ritmo_iniciar(&ritmo, &partitura, RADIO_NOTA, (Rectangle){110, 130, 1060, 500});
    partida_iniciar(jugador);
    pausa = 0;
    vida = 1.0f;
    fase = FASE_JUGANDO;
}

//Perfecto da un poquito de vida, fallar quita
static void cambiar_vida(int tipo)
{
    if (tipo == 0) vida += 0.03f;
    else if (tipo == 1) vida += 0.01f;
    else vida -= 0.12f;
    vida = fminf(fmaxf(vida, 0.0f), 1.0f);
}

//Termino la cancion (o se acabo la vida): se guarda el JSON y, con cuenta, se sube
static void terminar_cancion(int victoria)
{
    gano = victoria;
    soltar_cancion();
    const MapaLibre *m = &mapas[elegido];
    if (m->del_juego || m->mapa_id[0] == '\0')
    {
        snprintf(mensaje_subida, sizeof(mensaje_subida), "Cancion del juego: no cuenta para el ranking");
        fase = FASE_RESULTADO;
        return;
    }
    const char *archivo = partida_exportar_libre(m->mapa_id, gano, ritmo.tiempo, ritmo.perfectos, ritmo.buenos, ritmo.fallos);

    if (!cuenta_activa()) snprintf(mensaje_subida, sizeof(mensaje_subida), "Invitado: la partida solo se guarda en esta compu");
    else if (cuenta_subir_partida(archivo)) snprintf(mensaje_subida, sizeof(mensaje_subida), "Subida a tu cuenta: %s", cuenta_mensaje());
    else snprintf(mensaje_subida, sizeof(mensaje_subida), "No se pudo subir (%s)", cuenta_mensaje());
    fase = FASE_RESULTADO;
}

static void actualizar_cancion(float dt)
{
    if (IsKeyPressed(KEY_P))
    {
        pausa = !pausa;
        if (musica_cargada)
        {
            if (pausa) PauseMusicStream(musica);
            else ResumeMusicStream(musica);
        }
    }
    if (pausa)
    {
        if (IsKeyPressed(KEY_ESCAPE)) //salir sin guardar
        {
            soltar_cancion();
            fase = FASE_LISTA;
        }
        return;
    }

    if (musica_cargada)
    {
        UpdateMusicStream(musica);
        if (!IsMusicStreamPlaying(musica))
        {
            terminar_cancion(1);
            return;
        }
        ritmo.tiempo = GetMusicTimePlayed(musica);
    }
    else
    {
        ritmo.tiempo += dt; //sin bocinas: termina 2 segundos despues de la ultima nota
        if (ritmo.tiempo > ritmo_ultima(&ritmo) + 2.0f)
        {
            terminar_cancion(1);
            return;
        }
    }

    int tipo = ritmo_clic(&ritmo);
    if (tipo >= 0) cambiar_vida(tipo);
    while (ritmo_perdida(&ritmo)) cambiar_vida(2);

    if (vida <= 0.0f) terminar_cancion(0);
}


// 3.- ACTUALIZAR
int libre_actualizar(float dt)
{
    if (fase == FASE_JUGANDO)
    {
        actualizar_cancion(dt);
        return 0;
    }
    if (fase == FASE_RESULTADO)
    {
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_ESCAPE)) fase = FASE_LISTA;
        return 0;
    }

    //Lista: flechas para elegir, Enter para jugar, F5 para volver a leer la carpeta, Esc para salir
    if (IsKeyPressed(KEY_ESCAPE)) return 1;
    if (IsKeyPressed(KEY_F5)) buscar_mapas();
    if (num_mapas == 0) return 0;
    if (IsKeyPressed(KEY_DOWN)) elegido = (elegido + 1) % num_mapas;
    if (IsKeyPressed(KEY_UP)) elegido = (elegido + num_mapas - 1) % num_mapas;
    if (IsKeyPressed(KEY_ENTER)) empezar_cancion(&mapas[elegido]);
    return 0;
}


// 4.- DIBUJAR
static void centrado(const char *texto, int y, int tam, Color color)
{
    texto_dibujar(texto, GetScreenWidth() / 2 - texto_medir(texto, tam) / 2, y, tam, color);
}

static void dibujar_lista(void)
{
    centrado("MODO LIBRE", 50, 56, PINK);
    if (num_mapas == 0)
    {
        centrado("No hay canciones", 250, 26, RAYWHITE);
        return;
    }

    //Se ven 7 renglones; la lista se recorre para que el elegido siempre se vea
    int primero = elegido - FILAS_VISIBLES / 2;
    if (primero > num_mapas - FILAS_VISIBLES) primero = num_mapas - FILAS_VISIBLES;
    if (primero < 0) primero = 0;
    for (int i = primero; i < num_mapas && i < primero + FILAS_VISIBLES; i++)
    {
        Rectangle r = {140, 150.0f + (i - primero) * 66, 1000, 56};
        int activo = (i == elegido);
        DrawRectangleRec(r, activo ? (Color){90, 60, 140, 255} : (Color){50, 40, 65, 255});
        DrawRectangleLinesEx(r, 2, activo ? PINK : GRAY);
        texto_dibujar(TextFormat("%s - %s", mapas[i].artista, mapas[i].titulo), (int)r.x + 20, (int)r.y + 15, 26, activo ? PINK : RAYWHITE);
        const char *datos = TextFormat("%s%s   %.0f bpm   %d notas", mapas[i].del_juego ? "del juego   " : "", mapas[i].dificultad, mapas[i].bpm, mapas[i].num_notas);
        texto_dibujar(datos, (int)(r.x + r.width) - 20 - texto_medir(datos, 20), (int)r.y + 19, 20, LIGHTGRAY);
    }
    centrado(TextFormat("%s%s", jugador, cuenta_activa() ? "" : " (invitado)"), 625, 22, GOLD);
    centrado("Enter: jugar   Esc: menu", 665, 20, GRAY);
}

static void dibujar_cancion(void)
{
    ritmo_dibujar(&ritmo);

    //Barra de vida, cancion, puntaje, precision y combo
    DrawRectangle(20, 20, 400, 16, (Color){60, 40, 70, 255});
    DrawRectangle(20, 20, (int)(400 * vida), 16, vida > 0.3f ? PINK : RED);
    DrawRectangleLines(20, 20, 400, 16, RAYWHITE);
    const MapaLibre *m = &mapas[elegido];
    texto_dibujar(TextFormat("%s - %s (%s)", m->artista, m->titulo, m->dificultad), 20, 44, 20, LIGHTGRAY);
    const char *marcador = TextFormat("%08d", ritmo_puntaje(&ritmo));
    texto_dibujar(marcador, GetScreenWidth() - 20 - texto_medir(marcador, 40), 32, 40, RAYWHITE); //abajo de los FPS
    const char *prec = TextFormat("%.2f %%", ritmo_precision(&ritmo));
    texto_dibujar(prec, GetScreenWidth() - 20 - texto_medir(prec, 24), 78, 24, LIGHTGRAY);
    if (ritmo.combo > 0) texto_dibujar(TextFormat("%dx", ritmo.combo), 20, GetScreenHeight() - 60, 40, RAYWHITE);

    //Lo que falta de la cancion
    DrawRectangle(0, GetScreenHeight() - 6, (int)(GetScreenWidth() * fminf(ritmo.tiempo / ritmo_ultima(&ritmo), 1.0f)), 6, PINK);

    if (pausa)
    {
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, 0.6f));
        centrado("PAUSA", 300, 60, PINK);
        centrado("P: continuar   Esc: salir sin guardar", 380, 24, RAYWHITE);
    }
}

static void dibujar_resultado(void)
{
    const MapaLibre *m = &mapas[elegido];
    centrado(gano ? "CANCION COMPLETA" : "TE QUEDASTE SIN VIDA", 60, 48, gano ? GOLD : RED);
    centrado(TextFormat("%s - %s (%s)", m->artista, m->titulo, m->dificultad), 125, 24, LIGHTGRAY);

    const char *letra = ritmo_calificacion(ritmo_precision(&ritmo));
    Color c = letra[0] == 'S' ? GOLD : (letra[0] == 'A' ? GREEN : (letra[0] == 'B' ? SKYBLUE : (letra[0] == 'C' ? PURPLE : RED)));
    texto_dibujar(letra, 300 - texto_medir(letra, 200) / 2, 190, 200, c);

    int x = 560;
    texto_dibujar(TextFormat("Puntaje: %d", ritmo_puntaje(&ritmo)), x, 200, 34, RAYWHITE);
    texto_dibujar(TextFormat("Precision: %.2f %%", ritmo_precision(&ritmo)), x, 250, 30, RAYWHITE);
    texto_dibujar(TextFormat("Combo maximo: %dx", ritmo.max_combo), x, 295, 30, RAYWHITE);
    texto_dibujar(TextFormat("Perfectos: %d", ritmo.perfectos), x, 350, 26, SKYBLUE);
    texto_dibujar(TextFormat("Bien: %d", ritmo.buenos), x, 385, 26, GREEN);
    texto_dibujar(TextFormat("Fallos: %d", ritmo.fallos), x, 420, 26, RED);

    centrado(mensaje_subida, 520, 22, cuenta_activa() ? GOLD : GRAY);
    centrado("Enter: regresar a la lista", 640, 22, GRAY);
}

void libre_dibujar(void)
{
    ClearBackground(COLOR_FONDO);
    if (fase == FASE_LISTA) dibujar_lista();
    else if (fase == FASE_JUGANDO) dibujar_cancion();
    else dibujar_resultado();
}

void libre_terminar(void)
{
    soltar_cancion();
}
