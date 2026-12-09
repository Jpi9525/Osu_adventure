#include "libre.h"
#include "raylib.h"
#include "partitura.h"
#include "partida.h"
#include "cuenta.h"
#include "texto.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define CARPETA_CANCIONES "canciones"
#define MAX_MAPAS 32
#define FILAS_VISIBLES 7

//Las mismas reglas del combate
#define TIEMPO_APARICION 1.0f //segundos antes del golpe en que aparece la nota
#define VENTANA_PERFECTO 0.08f
#define VENTANA_BIEN 0.18f
#define RADIO_NOTA 50.0f
#define DURACION_JUICIO 0.6f

#define COLOR_FONDO (Color){35, 20, 45, 255}
#define COLOR_NOTA (Color){150, 90, 200, 255}

//Un mapa de la carpeta canciones/ (lo que dice el principio de su mapa.txt)
typedef struct MapaLibre
{
    char carpeta[MAX_RUTA];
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
static float tiempo; //el reloj es la cancion
static int pausa;
static int nota_actual, perfectos, buenos, fallos, combo, max_combo;
static float vida; //de 0 a 1
static int gano;
static const char *juicio_texto;
static Color juicio_color;
static Vector2 juicio_pos;
static float juicio_inicio;
static char mensaje_subida[256];


// 1.- LISTA DE CANCIONES
//Lee lo de arriba del mapa.txt (clave=valor) y cuenta las notas
static int leer_mapa(MapaLibre *m, const char *carpeta)
{
    char ruta[MAX_RUTA];
    snprintf(ruta, sizeof(ruta), "%s/mapa.txt", carpeta);
    FILE *f = fopen(ruta, "r");
    if (f == NULL) return 0;

    memset(m, 0, sizeof(MapaLibre));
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

//Cada carpeta de canciones/ que tenga un mapa.txt es una cancion
static void buscar_mapas(void)
{
    num_mapas = 0;
    if (!DirectoryExists(CARPETA_CANCIONES)) MakeDirectory(CARPETA_CANCIONES);
    FilePathList lista = LoadDirectoryFiles(CARPETA_CANCIONES);
    for (unsigned int i = 0; i < lista.count && num_mapas < MAX_MAPAS; i++)
    {
        if (!IsPathFile(lista.paths[i]) && leer_mapa(&mapas[num_mapas], lista.paths[i])) num_mapas++;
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
    char ruta[MAX_RUTA];
    snprintf(ruta, sizeof(ruta), "%s/mapa.txt", m->carpeta);
    partitura_cargada = partitura_leer(&partitura, ruta);
    if (!partitura_cargada) return;

    //En el zip la musica viene junto al mapa.txt (musica=cancion.ogg)
    snprintf(ruta, sizeof(ruta), "%s/%s", m->carpeta, GetFileName(partitura.archivo_musica));
    musica = LoadMusicStream(ruta);
    musica_cargada = IsAudioDeviceReady() && IsMusicValid(musica);
    if (!musica_cargada && IsMusicValid(musica)) UnloadMusicStream(musica); //sin bocinas se libera de una vez
    if (musica_cargada)
    {
        musica.looping = false;
        PlayMusicStream(musica);
    }

    partida_iniciar(jugador);
    tiempo = 0.0f;
    pausa = 0;
    nota_actual = perfectos = buenos = fallos = combo = max_combo = 0;
    vida = 1.0f;
    juicio_texto = NULL;
    fase = FASE_JUGANDO;
}

static float tiempo_de_nota(int n)
{
    return partitura.desfase + partitura.notas[n].beat * (60.0f / partitura.bpm);
}

//El mapa usa las coordenadas del area de ritmo del combate (555 a 1105, 175 a 545); aqui se estira a casi toda la pantalla
static Vector2 en_pantalla(int n)
{
    Vector2 p = partitura.notas[n].pos;
    return (Vector2){110.0f + (p.x - 555.0f) / 550.0f * 1060.0f, 130.0f + (p.y - 175.0f) / 370.0f * 500.0f};
}

static int puntaje(void)
{
    return perfectos * 300 + buenos * 100;
}

static float precision(void)
{
    int total = perfectos + buenos + fallos;
    return total == 0 ? 100.0f : puntaje() * 100.0f / (total * 300.0f);
}

static const char *calificacion(float p)
{
    if (p >= 95.0f) return "S";
    if (p >= 90.0f) return "A";
    if (p >= 80.0f) return "B";
    if (p >= 70.0f) return "C";
    return "D";
}

//0 = perfecto, 1 = bien, 2 = fallo. Fallar quita vida y rompe el combo
static void calificar(int tipo)
{
    if (tipo == 0)
    {
        perfectos++;
        combo++;
        vida += 0.03f;
        juicio_texto = "PERFECTO";
        juicio_color = SKYBLUE;
    }
    else if (tipo == 1)
    {
        buenos++;
        combo++;
        vida += 0.01f;
        juicio_texto = "BIEN";
        juicio_color = GREEN;
    }
    else
    {
        fallos++;
        combo = 0;
        vida -= 0.12f;
        juicio_texto = "FALLO";
        juicio_color = RED;
    }
    if (combo > max_combo) max_combo = combo;
    vida = fminf(fmaxf(vida, 0.0f), 1.0f);
    juicio_pos = en_pantalla(nota_actual);
    juicio_inicio = tiempo;
    nota_actual++;
}

//Termino la cancion (o se acabo la vida): se guarda el JSON y, con cuenta, se sube
static void terminar_cancion(int victoria)
{
    gano = victoria;
    soltar_cancion();
    const MapaLibre *m = &mapas[elegido];
    const char *archivo = partida_exportar_libre(m->mapa_id, gano, tiempo, perfectos, buenos, fallos);

    if (m->mapa_id[0] == '\0') snprintf(mensaje_subida, sizeof(mensaje_subida), "Este mapa no trae mapa_id: solo se guardo en la compu");
    else if (!cuenta_activa()) snprintf(mensaje_subida, sizeof(mensaje_subida), "Invitado: la partida solo se guarda en esta compu");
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
        tiempo = GetMusicTimePlayed(musica);
    }
    else
    {
        tiempo += dt; //sin bocinas: termina 2 segundos despues de la ultima nota
        if (tiempo > tiempo_de_nota(partitura.num_notas - 1) + 2.0f)
        {
            terminar_cancion(1);
            return;
        }
    }

    //Clic (o Z / X) sobre la nota que sigue
    int pico = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsKeyPressed(KEY_Z) || IsKeyPressed(KEY_X);
    if (pico && nota_actual < partitura.num_notas)
    {
        float falta = tiempo_de_nota(nota_actual) - tiempo;
        if (falta <= TIEMPO_APARICION && CheckCollisionPointCircle(GetMousePosition(), en_pantalla(nota_actual), RADIO_NOTA))
        {
            float error = fabsf(falta);
            calificar(error <= VENTANA_PERFECTO ? 0 : (error <= VENTANA_BIEN ? 1 : 2));
        }
    }

    //Las que ya pasaron sin clic son fallo
    while (nota_actual < partitura.num_notas && tiempo > tiempo_de_nota(nota_actual) + VENTANA_BIEN)
    {
        calificar(2);
    }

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
        centrado("No hay canciones en la carpeta canciones/", 250, 26, RAYWHITE);
        centrado("En la pagina: Mapas -> Preparar descarga -> Descargar .zip", 300, 22, LIGHTGRAY);
        centrado("Descomprime el zip dentro de canciones/ y presiona F5", 335, 22, LIGHTGRAY);
        centrado("Esc: regresar al menu", 660, 20, GRAY);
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
        const char *datos = TextFormat("%s   %.0f bpm   %d notas", mapas[i].dificultad, mapas[i].bpm, mapas[i].num_notas);
        texto_dibujar(datos, (int)(r.x + r.width) - 20 - texto_medir(datos, 20), (int)r.y + 19, 20, LIGHTGRAY);
    }
    centrado(TextFormat("%s%s", jugador, cuenta_activa() ? "" : " (invitado)"), 625, 22, GOLD);
    centrado("Flechas: elegir   Enter: jugar   F5: volver a leer la carpeta   Esc: menu", 665, 20, GRAY);
}

static void dibujar_nota(int n)
{
    float falta = tiempo_de_nota(n) - tiempo;
    float progreso = fminf(1.0f - falta / TIEMPO_APARICION, 1.0f);
    float radio_anillo = RADIO_NOTA * 3.0f - RADIO_NOTA * 2.0f * progreso; //el anillo se cierra hasta el borde de la nota
    Vector2 p = en_pantalla(n);
    Color c = (n == nota_actual) ? PINK : COLOR_NOTA;
    DrawCircleV(p, RADIO_NOTA, Fade(c, progreso));
    DrawCircleLinesV(p, RADIO_NOTA, Fade(RAYWHITE, progreso));
    DrawRing(p, radio_anillo - 3, radio_anillo, 0, 360, 40, Fade(RAYWHITE, progreso));
    const char *numero = TextFormat("%d", n % 9 + 1);
    texto_dibujar(numero, (int)p.x - texto_medir(numero, 40) / 2, (int)p.y - 20, 40, Fade(RAYWHITE, progreso));
}

static void dibujar_cancion(void)
{
    //Las notas visibles: una linea hacia la que sigue y se dibujan de atras para adelante
    int ultima = nota_actual;
    while (ultima + 1 < partitura.num_notas && tiempo_de_nota(ultima + 1) - tiempo <= TIEMPO_APARICION) ultima++;
    for (int n = nota_actual; n < ultima; n++)
    {
        DrawLineEx(en_pantalla(n), en_pantalla(n + 1), 3, Fade(COLOR_NOTA, 0.4f));
    }
    for (int n = ultima; n >= nota_actual && n < partitura.num_notas; n--) dibujar_nota(n);

    //PERFECTO / BIEN / FALLO sube y se desvanece
    float t = (tiempo - juicio_inicio) / DURACION_JUICIO;
    if (juicio_texto != NULL && t <= 1.0f)
    {
        int x = (int)juicio_pos.x - texto_medir(juicio_texto, 30) / 2;
        texto_dibujar(juicio_texto, x, (int)(juicio_pos.y - RADIO_NOTA - 30 - t * 30), 30, Fade(juicio_color, 1.0f - t));
    }

    //Barra de vida, cancion, puntaje, precision y combo
    DrawRectangle(20, 20, 400, 16, (Color){60, 40, 70, 255});
    DrawRectangle(20, 20, (int)(400 * vida), 16, vida > 0.3f ? PINK : RED);
    DrawRectangleLines(20, 20, 400, 16, RAYWHITE);
    const MapaLibre *m = &mapas[elegido];
    texto_dibujar(TextFormat("%s - %s (%s)", m->artista, m->titulo, m->dificultad), 20, 44, 20, LIGHTGRAY);
    const char *marcador = TextFormat("%08d", puntaje());
    texto_dibujar(marcador, GetScreenWidth() - 20 - texto_medir(marcador, 40), 32, 40, RAYWHITE); //abajo de los FPS
    const char *prec = TextFormat("%.2f %%", precision());
    texto_dibujar(prec, GetScreenWidth() - 20 - texto_medir(prec, 24), 78, 24, LIGHTGRAY);
    if (combo > 0) texto_dibujar(TextFormat("%dx", combo), 20, GetScreenHeight() - 60, 40, RAYWHITE);

    //Lo que falta de la cancion
    float fin = tiempo_de_nota(partitura.num_notas - 1);
    DrawRectangle(0, GetScreenHeight() - 6, (int)(GetScreenWidth() * fminf(tiempo / fin, 1.0f)), 6, PINK);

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

    const char *letra = calificacion(precision());
    Color c = letra[0] == 'S' ? GOLD : (letra[0] == 'A' ? GREEN : (letra[0] == 'B' ? SKYBLUE : (letra[0] == 'C' ? PURPLE : RED)));
    texto_dibujar(letra, 300 - texto_medir(letra, 200) / 2, 190, 200, c);

    int x = 560;
    texto_dibujar(TextFormat("Puntaje: %d", puntaje()), x, 200, 34, RAYWHITE);
    texto_dibujar(TextFormat("Precision: %.2f %%", precision()), x, 250, 30, RAYWHITE);
    texto_dibujar(TextFormat("Combo maximo: %dx", max_combo), x, 295, 30, RAYWHITE);
    texto_dibujar(TextFormat("Perfectos: %d", perfectos), x, 350, 26, SKYBLUE);
    texto_dibujar(TextFormat("Bien: %d", buenos), x, 385, 26, GREEN);
    texto_dibujar(TextFormat("Fallos: %d", fallos), x, 420, 26, RED);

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
