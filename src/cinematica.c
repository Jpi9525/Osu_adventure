#include "cinematica.h"
#include "caballero.h"
#include "luz.h"
#include "texto.h"
#include "rlgl.h"
#include <math.h>
#include <stdio.h> //para NULL

#define SEG_POR_CUADRO 7.5f //8 cuadros = 60 s el inicio, 4 cuadros = 30 s el final
#define ENTRADA 0.6f //segundos que tarda un cuadro en aparecer
#define LETRAS_POR_SEG 30.0f //el texto sale letra por letra
#define CUADROS_POR_PAGINA 4

#define COLOR_PAGINA (Color){20, 16, 28, 255}
#define COLOR_MARCO (Color){201, 162, 74, 255}
#define COLOR_GLOBO (Color){240, 228, 196, 255}
#define COLOR_TUNICA (Color){55, 40, 110, 255} //igual que el sombrero del brujo
#define COLOR_PIEL (Color){170, 150, 135, 255}
#define COLOR_MASCARA (Color){95, 55, 150, 255}
#define SIN_TEXTURA (Texture2D){0}

//Un cuadro del comic: su texto, su escena y las caras que pone
typedef struct Cuadro
{
    const char *texto;
    void (*escena)(float t, int ancho, int alto); //t = segundos desde que aparecio
    Expresion cara_heroe;
    Expresion cara_brujo;
} Cuadro;

//Donde va cada cuadro en la pagina (dos renglones, uno ancho y uno angosto)
static const Rectangle MARCOS[CUADROS_POR_PAGINA] = {
    {30, 30, 720, 300}, {770, 30, 480, 300},
    {30, 350, 480, 300}, {530, 350, 720, 300}
};

static RenderTexture2D lienzos[CUADROS_POR_PAGINA]; //una textura por lugar de la pagina
static Texture2D tex_pasto, tex_tierra, tex_piedra, tex_hojas, tex_madera;
static Rostro *mascara; //la del heroe
static Rostro *brujo;

static const Cuadro *cuadros;
static int num_cuadros;
static int actual; //el cuadro que va apareciendo
static float tiempo_cuadro; //segundos desde que aparecio el actual
static float aparecio[8]; //tiempo en que aparecio cada cuadro
static float tiempo; //tiempo total de la cinematica
static int pausa = 0; //P: pausa y reanuda


// 1.- TEXTURAS
static Color pixel_pasto(int i, int j)
{
    float k = 0.75f + 0.35f * ruido(i, j);
    return (Color){(unsigned char)(70 * k), (unsigned char)(140 * k), (unsigned char)(55 * k), 255};
}

static Color pixel_tierra(int i, int j)
{
    float k = 0.8f + 0.3f * ruido(i * 3, j * 3);
    return (Color){(unsigned char)(150 * k), (unsigned char)(115 * k), (unsigned char)(75 * k), 255};
}

static Color pixel_piedra(int i, int j)
{
    float k = 0.7f + 0.3f * ruido(i / 4, j / 4);
    if (j % 16 == 0 || (i + (j / 16) * 8) % 16 == 0) k = 0.45f; //las juntas entre piedras
    return (Color){(unsigned char)(140 * k), (unsigned char)(135 * k), (unsigned char)(130 * k), 255};
}

static Color pixel_hojas(int i, int j)
{
    float k = 0.6f + 0.5f * ruido(i * 2, j * 2);
    return (Color){(unsigned char)(50 * k), (unsigned char)(120 * k), (unsigned char)(45 * k), 255};
}

static Color pixel_madera(int i, int j)
{
    float k = 0.75f + 0.2f * sinf(j * 0.8f + ruido(i, j) * 2.0f);
    if (i % 16 == 0) k = 0.5f; //separacion entre tablas
    return (Color){(unsigned char)(130 * k), (unsigned char)(85 * k), (unsigned char)(50 * k), 255};
}


// 2.- PIEZAS DE LAS ESCENAS
//Un cuadro se queda en la pagina hasta que se llena, pero solo se mueve mientras es el cuadro actual
static float mover(float t)
{
    return fminf(t, SEG_POR_CUADRO);
}

static Camera3D poner_camara(Vector3 pos, Vector3 objetivo, float fov)
{
    Camera3D c = {0};
    c.position = pos;
    c.target = objetivo;
    c.up = (Vector3){0.0f, 1.0f, 0.0f};
    c.fovy = fov;
    c.projection = CAMERA_PERSPECTIVE;
    luz_poner_camara((Vector3){pos.x - objetivo.x, pos.y - objetivo.y, pos.z - objetivo.z});
    return c;
}

static void poner_luces(float ambiente, Vector3 sol, Color color, float intensidad)
{
    luz_poner_ambiente(ambiente);
    luz_poner_sol(sol, color, intensidad);
    luz_quitar_antorchas();
}

static void cielo(int ancho, int alto, Color arriba, Color abajo)
{
    DrawRectangleGradientV(0, 0, ancho, alto, arriba, abajo);
}

static void piso_pasto(void)
{
    luz_caja_baldosa((Vector3){0.0f, -0.05f, 0.0f}, (Vector3){16.0f, 0.1f, 12.0f}, tex_pasto, WHITE, MAT_PASTO, 2.0f);
}

static void camino(void)
{
    luz_caja_baldosa((Vector3){0.0f, 0.0f, 0.0f}, (Vector3){16.0f, 0.02f, 1.6f}, tex_tierra, WHITE, MAT_PIEDRA, 2.0f);
}

static void arbol(Vector3 p, float escala)
{
    luz_cilindro(p, 0.12f * escala, 0.09f * escala, 1.1f * escala, SIN_TEXTURA, (Color){110, 75, 45, 255}, MAT_CUERO);
    luz_esfera((Vector3){p.x, p.y + 1.5f * escala, p.z}, (Vector3){0.65f * escala, 0.75f * escala, 0.65f * escala}, tex_hojas, WHITE, MAT_PASTO);
}

static void caballero(Vector3 pies, float giro, int caminando, float t, Rostro *cara)
{
    AnimCaballero a = {0};
    a.giro = giro;
    a.caminar = caminando ? 1.0f : 0.0f;
    a.fase = t * 7.0f;
    a.tiempo = t;
    caballero_dibujar(&a, pies, cara);
}

//El brujo de cuerpo completo: tunica, brazos y la misma cabeza del combate
//brazos: 0 = abajo, 1 = arriba. derrotado: 0 = de pie, 1 = hincado y agachado
static void brujo_completo(Vector3 pies, float giro, float brazos, float derrotado)
{
    rlPushMatrix();
        rlTranslatef(pies.x, pies.y - 0.45f * derrotado, pies.z);
        rlRotatef(giro, 0, 1, 0);
        rlRotatef(20.0f * derrotado, 1, 0, 0);

        luz_cilindro((Vector3){0, 0, 0}, 0.5f, 0.2f, 1.45f, SIN_TEXTURA, COLOR_TUNICA, MAT_TELA);
        luz_cilindro((Vector3){0, 0.85f, 0}, 0.34f, 0.32f, 0.08f, SIN_TEXTURA, (Color){200, 160, 60, 255}, MAT_ACERO); //cinturon dorado

        //Los brazos giran desde el hombro hacia los lados y arriba
        for (int lado = -1; lado <= 1; lado += 2)
        {
            rlPushMatrix();
                rlTranslatef(lado * 0.27f, 1.32f, 0.0f);
                rlRotatef(lado * (12.0f + 118.0f * brazos), 0, 0, 1);
                rlRotatef(-25.0f * brazos, 1, 0, 0);
                luz_caja((Vector3){0, -0.28f, 0}, (Vector3){0.15f, 0.56f, 0.15f}, SIN_TEXTURA, COLOR_TUNICA, MAT_TELA);
                luz_esfera((Vector3){0, -0.6f, 0}, (Vector3){0.08f, 0.08f, 0.08f}, SIN_TEXTURA, COLOR_PIEL, MAT_CUERO);
            rlPopMatrix();
        }

        rlPushMatrix();
            rlTranslatef(0.0f, 1.72f, 0.0f);
            rlScalef(0.26f, 0.26f, 0.26f);
            rostro_dibujar_3d(brujo);
        rlPopMatrix();
    rlPopMatrix();
}

//Chispas moradas de la maldicion: giran alrededor de un punto
static void chispas(Vector3 centro, float radio, float t, int cuantas, float tam_max)
{
    for (int i = 0; i < cuantas; i++)
    {
        float a = t * 3.0f + i * 6.283f / cuantas;
        float y = sinf(t * 2.0f + i) * radio * 0.5f;
        float tam = tam_max * (0.5f + 0.5f * sinf(t * 8.0f + i));
        DrawSphere((Vector3){centro.x + cosf(a) * radio, centro.y + y, centro.z + sinf(a) * radio}, tam, (Color){190, 110, 255, 255});
    }
}

static void castillo(Vector3 c)
{
    luz_caja_baldosa((Vector3){c.x, c.y + 1.5f, c.z}, (Vector3){6.0f, 3.0f, 0.8f}, tex_piedra, WHITE, MAT_PIEDRA, 1.0f);
    for (int lado = -1; lado <= 1; lado += 2)
    {
        Vector3 torre = {c.x + lado * 3.3f, c.y, c.z};
        luz_cilindro(torre, 0.9f, 0.9f, 4.2f, tex_piedra, WHITE, MAT_PIEDRA);
        luz_cilindro((Vector3){torre.x, 4.2f, torre.z}, 1.1f, 0.0f, 1.5f, SIN_TEXTURA, (Color){90, 40, 60, 255}, MAT_TELA);
        DrawCube((Vector3){torre.x, 3.0f, torre.z + 0.88f}, 0.25f, 0.4f, 0.05f, (Color){255, 200, 90, 255}); //ventana prendida
    }
    DrawCube((Vector3){c.x, c.y + 0.8f, c.z + 0.41f}, 1.3f, 1.6f, 0.05f, (Color){30, 20, 20, 255}); //la puerta
    for (int i = -2; i <= 2; i++) //almenas
    {
        luz_caja((Vector3){c.x + i * 1.2f, c.y + 3.2f, c.z}, (Vector3){0.6f, 0.4f, 0.8f}, tex_piedra, WHITE, MAT_PIEDRA);
    }
}

static void estrellas(int ancho, int alto)
{
    for (int i = 0; i < 60; i++)
    {
        int x = (int)(ruido(i, 7) * ancho);
        int y = (int)(ruido(i, 13) * alto * 0.6f);
        DrawPixel(x, y, (Color){255, 255, 230, 200});
    }
}


// 3.- ESCENAS DEL INICIO
//1: el heroe va por el camino, todavia sin mascara
static void escena_camino(float t, int ancho, int alto)
{
    cielo(ancho, alto, (Color){120, 175, 230, 255}, (Color){215, 230, 240, 255});
    poner_luces(0.4f, (Vector3){0.3f, 1.0f, 0.6f}, (Color){255, 244, 220, 255}, 0.7f);
    Camera3D cam = poner_camara((Vector3){0.0f, 1.8f, 6.0f}, (Vector3){0.0f, 1.0f, 0.0f}, 40.0f);
    BeginMode3D(cam);
        piso_pasto();
        camino();
        for (int i = -3; i <= 3; i++) arbol((Vector3){i * 2.3f, 0.0f, -2.2f - (i % 2) * 0.6f}, 1.0f + 0.15f * (i % 2));
        caballero((Vector3){-2.5f + mover(t) * 0.45f, 0.0f, 0.2f}, 70.0f, t < SEG_POR_CUADRO, t, NULL);
    EndMode3D();
}

//2: se topa con el brujo (sale de una nube morada)
static void escena_encuentro(float t, int ancho, int alto)
{
    cielo(ancho, alto, (Color){110, 150, 210, 255}, (Color){200, 210, 230, 255});
    poner_luces(0.38f, (Vector3){0.3f, 1.0f, 0.6f}, (Color){255, 244, 220, 255}, 0.65f);
    Camera3D cam = poner_camara((Vector3){0.0f, 1.7f, 5.0f}, (Vector3){0.0f, 1.1f, 0.0f}, 38.0f);
    BeginMode3D(cam);
        piso_pasto();
        camino();
        arbol((Vector3){-3.0f, 0.0f, -2.0f}, 1.1f);
        arbol((Vector3){3.2f, 0.0f, -2.4f}, 1.0f);
        caballero((Vector3){-1.1f, 0.0f, 0.2f}, 60.0f, 0, t, NULL);
        if (t > 0.8f) brujo_completo((Vector3){1.2f, 0.0f, 0.0f}, -60.0f, 0.0f, 0.0f);

        //La nube morada se hace grande y se desvanece
        float humo = t / 1.6f;
        if (humo < 1.0f)
        {
            for (int i = 0; i < 6; i++)
            {
                Vector3 p = {1.2f + cosf(i * 1.05f) * 0.5f * humo, 0.9f + sinf(i * 2.1f) * 0.6f, sinf(i * 1.05f) * 0.4f};
                DrawSphere(p, 0.3f + 0.6f * humo, Fade((Color){120, 70, 170, 255}, 1.0f - humo));
            }
        }
    EndMode3D();
}

//3: el brujo lo maldice (luz morada en las manos)
static void escena_maldicion(float t, int ancho, int alto)
{
    cielo(ancho, alto, (Color){60, 40, 90, 255}, (Color){140, 110, 160, 255});
    poner_luces(0.25f, (Vector3){0.3f, 1.0f, 0.6f}, (Color){200, 190, 230, 255}, 0.4f);
    float pulso = 0.5f + 0.5f * sinf(t * 6.0f);
    luz_agregar_antorcha((Vector3){1.1f, 2.2f, 0.5f}, (Color){180, 90, 255, 255}, 1.2f + pulso, 5.0f);
    Camera3D cam = poner_camara((Vector3){0.3f, 1.9f, 5.2f}, (Vector3){0.0f, 1.5f, 0.0f}, 40.0f);
    BeginMode3D(cam);
        piso_pasto();
        camino();
        caballero((Vector3){-1.1f, 0.0f, 0.2f}, 60.0f, 0, t, NULL);
        float brazos = fminf(t / 1.0f, 1.0f);
        brujo_completo((Vector3){1.2f, 0.0f, 0.0f}, -60.0f, brazos, 0.0f);

        //La magia se junta arriba de la cabeza del brujo y viaja a la cara del heroe
        Vector3 manos = {1.15f, 2.2f, 0.05f};
        DrawSphere(manos, 0.1f + 0.1f * brazos + 0.03f * pulso, (Color){200, 130, 255, 255});
        Vector3 cara = {-1.0f, 1.5f, 0.35f};
        if (t > 1.0f)
        {
            for (int i = 0; i < 12; i++)
            {
                float k = fmodf((t - 1.0f) * 0.8f + i / 12.0f, 1.0f);
                Vector3 p = {manos.x + (cara.x - manos.x) * k, manos.y + (cara.y - manos.y) * k + sinf(k * 3.14f) * 0.4f, manos.z + (cara.z - manos.z) * k};
                DrawSphere(p, 0.05f + 0.03f * sinf(t * 10.0f + i), (Color){200, 120, 255, 255});
            }
        }
        chispas(manos, 0.3f, t, 8, 0.05f);
    EndMode3D();
}

//4: acercamiento: ya tiene la mascara
static void escena_mascara(float t, int ancho, int alto)
{
    cielo(ancho, alto, (Color){40, 20, 60, 255}, (Color){90, 50, 120, 255});
    poner_luces(0.3f, (Vector3){-0.4f, 0.6f, 0.8f}, (Color){230, 210, 255, 255}, 0.7f);
    Camera3D cam = poner_camara((Vector3){0.0f, 1.58f, 1.6f - mover(t) * 0.04f}, (Vector3){0.0f, 1.53f, 0.0f}, 28.0f);
    BeginMode3D(cam);
        caballero((Vector3){0.0f, 0.0f, 0.0f}, 0.0f, 0, t, mascara);
        chispas((Vector3){0.0f, 1.5f, 0.0f}, 0.34f, t, 12, 0.02f);
    EndMode3D();
}

//5: una nube que solo le llueve a el
static void escena_lluvia(float t, int ancho, int alto)
{
    cielo(ancho, alto, (Color){130, 180, 230, 255}, (Color){220, 232, 240, 255});
    poner_luces(0.4f, (Vector3){0.3f, 1.0f, 0.6f}, (Color){255, 244, 220, 255}, 0.7f);
    Camera3D cam = poner_camara((Vector3){0.0f, 1.9f, 6.0f}, (Vector3){0.0f, 1.2f, 0.0f}, 40.0f);
    float x = -1.5f + mover(t) * 0.35f;
    BeginMode3D(cam);
        piso_pasto();
        camino();
        arbol((Vector3){-3.5f, 0.0f, -2.2f}, 1.0f);
        arbol((Vector3){3.5f, 0.0f, -2.0f}, 1.1f);
        caballero((Vector3){x, 0.0f, 0.2f}, 80.0f, t < SEG_POR_CUADRO, t * 0.6f, mascara);

        for (int i = 0; i < 5; i++) //la nube sigue al heroe
        {
            luz_esfera((Vector3){x - 0.8f + i * 0.4f, 2.55f + (i % 2) * 0.12f, 0.2f}, (Vector3){0.45f, 0.3f, 0.4f}, SIN_TEXTURA, (Color){110, 110, 120, 255}, MAT_TELA);
        }
        for (int i = 0; i < 70; i++) //las gotas caen y vuelven a empezar arriba
        {
            float gx = x - 0.9f + ruido(i, 3) * 1.8f;
            float gz = 0.2f - 0.5f + ruido(i, 5) * 1.0f;
            float gy = 2.4f - fmodf(t * 5.0f + ruido(i, 9) * 2.4f, 2.4f);
            DrawLine3D((Vector3){gx, gy, gz}, (Vector3){gx, gy - 0.2f, gz}, (Color){70, 110, 200, 255});
        }
    EndMode3D();
}

//6: un rayo tumba un arbol junto a el
static void escena_rayo(float t, int ancho, int alto)
{
    int flash = (t > 1.5f && t < 1.65f) || (t > 1.8f && t < 1.9f);
    if (flash) cielo(ancho, alto, (Color){240, 240, 255, 255}, (Color){200, 200, 230, 255});
    else cielo(ancho, alto, (Color){50, 55, 75, 255}, (Color){100, 105, 125, 255});
    poner_luces(flash ? 0.9f : 0.28f, (Vector3){0.3f, 1.0f, 0.6f}, (Color){200, 205, 230, 255}, 0.5f);
    Camera3D cam = poner_camara((Vector3){0.4f, 1.9f, 5.5f}, (Vector3){0.4f, 1.2f, 0.0f}, 42.0f);
    BeginMode3D(cam);
        piso_pasto();
        camino();

        //El arbol: despues del rayo se cae hacia el heroe (gira desde su base)
        float caida = fminf(fmaxf((t - 1.7f) * 70.0f, 0.0f), 70.0f);
        rlPushMatrix();
            rlTranslatef(2.4f, 0.0f, -0.6f);
            rlRotatef(caida, 0, 0, 1);
            arbol((Vector3){0, 0, 0}, 1.3f);
        rlPopMatrix();

        //El heroe salta para atras cuando cae el arbol
        float atras = fminf(fmaxf((t - 2.2f) * 1.5f, 0.0f), 0.7f);
        caballero((Vector3){-0.6f - atras, 0.0f, 0.3f}, 50.0f, atras > 0.0f && atras < 0.7f, t, mascara);

        if (flash) //el rayo: una linea quebrada del cielo a la copa del arbol
        {
            Vector3 a = {2.2f, 6.0f, -0.6f};
            for (int i = 1; i <= 6; i++)
            {
                Vector3 b = {2.4f + (ruido(i, 21) - 0.5f) * 0.8f, 6.0f - i * 0.75f, -0.6f};
                if (i == 6) b.x = 2.4f;
                DrawCylinderEx(a, b, 0.05f, 0.05f, 4, (Color){255, 255, 200, 255});
                a = b;
            }
        }
    EndMode3D();
}

//7: de noche, cansado, mira el castillo
static void escena_noche(float t, int ancho, int alto)
{
    cielo(ancho, alto, (Color){10, 12, 35, 255}, (Color){50, 40, 80, 255});
    estrellas(ancho, alto);
    DrawCircle(ancho - 90, 60, 28, (Color){240, 235, 200, 255}); //la luna
    poner_luces(0.22f, (Vector3){-0.5f, 0.8f, 0.4f}, (Color){170, 180, 230, 255}, 0.45f);
    Camera3D cam = poner_camara((Vector3){-2.6f, 1.7f, 3.4f + mover(t) * 0.05f}, (Vector3){0.5f, 1.6f, -6.0f}, 45.0f);
    BeginMode3D(cam);
        piso_pasto();
        castillo((Vector3){0.5f, 0.0f, -8.0f});
        caballero((Vector3){-1.6f, 0.0f, 1.2f}, 160.0f, 0, t, mascara); //de espaldas, viendo el castillo
    EndMode3D();
}

//8: va por el brujo (con el titulo del juego)
static void escena_partida(float t, int ancho, int alto)
{
    cielo(ancho, alto, (Color){25, 20, 50, 255}, (Color){200, 110, 70, 255});
    poner_luces(0.3f, (Vector3){0.0f, 0.4f, -1.0f}, (Color){255, 170, 120, 255}, 0.6f);
    Camera3D cam = poner_camara((Vector3){0.0f, 1.9f, 4.0f}, (Vector3){0.0f, 1.5f, -4.0f}, 45.0f);
    BeginMode3D(cam);
        piso_pasto();
        luz_caja_baldosa((Vector3){0.0f, 0.0f, -2.0f}, (Vector3){1.6f, 0.02f, 10.0f}, tex_tierra, WHITE, MAT_PIEDRA, 2.0f);
        castillo((Vector3){0.0f, 0.0f, -6.5f});
        caballero((Vector3){0.0f, 0.0f, 1.5f - mover(t) * 0.3f}, 180.0f, t < SEG_POR_CUADRO, t, mascara);
    EndMode3D();

    //El titulo aparece poco a poco
    float a = fminf(fmaxf((t - 2.0f) / 1.5f, 0.0f), 1.0f);
    const char *titulo = "OSU ADVENTURE";
    const char *sub = "La mascara de la mala suerte";
    texto_dibujar(titulo, ancho / 2 - texto_medir(titulo, 44) / 2, 66, 44, Fade(COLOR_MARCO, a));
    texto_dibujar(sub, ancho / 2 - texto_medir(sub, 24) / 2, 116, 24, Fade(RAYWHITE, a));
}


// 4.- ESCENAS DEL FINAL
//1: el brujo cae derrotado dentro de la torre
static void escena_derrota(float t, int ancho, int alto)
{
    cielo(ancho, alto, (Color){28, 22, 38, 255}, (Color){8, 6, 12, 255});
    poner_luces(0.25f, (Vector3){0.2f, 1.0f, 0.5f}, (Color){255, 230, 200, 255}, 0.3f);
    luz_agregar_antorcha((Vector3){0.0f, 2.2f, -1.5f}, (Color){255, 140, 50, 255}, 1.4f, 7.0f);
    Camera3D cam = poner_camara((Vector3){0.0f, 1.8f, 4.8f}, (Vector3){0.0f, 1.0f, 0.0f}, 40.0f);
    BeginMode3D(cam);
        luz_caja_baldosa((Vector3){0.0f, -0.05f, 0.0f}, (Vector3){10.0f, 0.1f, 8.0f}, tex_madera, (Color){200, 185, 170, 255}, MAT_CUERO, 1.0f);
        luz_caja_baldosa((Vector3){0.0f, 2.0f, -2.5f}, (Vector3){10.0f, 4.0f, 0.4f}, tex_piedra, WHITE, MAT_PIEDRA, 1.0f);
        caballero((Vector3){-1.2f, 0.0f, 0.3f}, 60.0f, 0, t, mascara);
        float caer = fminf(t / 1.2f, 1.0f);
        brujo_completo((Vector3){1.2f, 0.0f, 0.0f}, -60.0f, 0.0f, caer);
        if (caer >= 1.0f) //estrellitas de mareado
        {
            for (int i = 0; i < 5; i++)
            {
                float a = t * 3.0f + i * 1.256f;
                DrawSphere((Vector3){1.2f + cosf(a) * 0.3f, 1.75f, 0.3f + sinf(a) * 0.3f}, 0.045f, (Color){255, 230, 80, 255});
            }
        }
    EndMode3D();
}

//2: la mascara se rompe en pedazos
static void escena_rompe(float t, int ancho, int alto)
{
    int rota = t > 2.0f;
    int flash = t > 2.0f && t < 2.15f;
    cielo(ancho, alto, flash ? (Color){255, 245, 255, 255} : (Color){40, 20, 60, 255}, (Color){100, 60, 130, 255});
    poner_luces(0.35f, (Vector3){-0.4f, 0.6f, 0.8f}, (Color){255, 245, 235, 255}, 0.7f);
    Camera3D cam = poner_camara((Vector3){0.0f, 1.58f, 1.6f}, (Vector3){0.0f, 1.53f, 0.0f}, 28.0f);
    BeginMode3D(cam);
        //Antes de romperse tiembla cada vez mas
        float temblor = rota ? 0.0f : t * 0.006f;
        rlPushMatrix();
            rlTranslatef(sinf(t * 47.0f) * temblor, cosf(t * 53.0f) * temblor, 0.0f);
            caballero((Vector3){0.0f, 0.0f, 0.0f}, 0.0f, 0, t, rota ? NULL : mascara);
        rlPopMatrix();

        if (rota) //los pedazos salen volando desde la cara
        {
            float k = t - 2.0f;
            for (int i = 0; i < 16; i++)
            {
                float dx = (ruido(i, 31) - 0.5f) * 2.0f;
                float dy = (ruido(i, 37) - 0.3f) * 1.5f;
                Vector3 p = {dx * k * 0.6f, 1.47f + dy * k * 0.6f - k * k * 0.5f, 0.2f + k * 0.3f};
                rlPushMatrix();
                    rlTranslatef(p.x, p.y, p.z);
                    rlRotatef(k * 300.0f + i * 40.0f, ruido(i, 41), 1.0f, ruido(i, 43));
                    luz_caja((Vector3){0, 0, 0}, (Vector3){0.06f, 0.05f, 0.01f}, SIN_TEXTURA, COLOR_MASCARA, MAT_MASCARA);
                rlPopMatrix();
            }
        }
    EndMode3D();
}

//3: sin mascara, bajo el sol
static void escena_sol(float t, int ancho, int alto)
{
    cielo(ancho, alto, (Color){100, 170, 240, 255}, (Color){230, 240, 250, 255});
    for (int i = 0; i < 12; i++) //rayos del sol
    {
        float a = t * 0.3f + i * 0.5236f;
        DrawLineEx((Vector2){90, 70}, (Vector2){90 + cosf(a) * 80, 70 + sinf(a) * 80}, 3, (Color){255, 230, 120, 200});
    }
    DrawCircle(90, 70, 36, (Color){255, 225, 110, 255});
    poner_luces(0.45f, (Vector3){-0.5f, 1.0f, 0.6f}, (Color){255, 245, 220, 255}, 0.8f);
    Camera3D cam = poner_camara((Vector3){0.0f, 1.8f, 6.0f}, (Vector3){0.0f, 1.0f, 0.0f}, 40.0f);
    BeginMode3D(cam);
        piso_pasto();
        camino();
        for (int i = -3; i <= 3; i++) arbol((Vector3){i * 2.3f + 1.0f, 0.0f, -2.2f - (i % 2) * 0.6f}, 1.0f);
        caballero((Vector3){-1.5f + mover(t) * 0.4f, 0.0f, 0.2f}, 70.0f, t < SEG_POR_CUADRO, t, NULL);
    EndMode3D();
}

//4: fin
static void escena_fin(float t, int ancho, int alto)
{
    ClearBackground(COLOR_PAGINA);
    float a = fminf(t / 1.5f, 1.0f);
    texto_dibujar("FIN", ancho / 2 - texto_medir("FIN", 90) / 2, alto / 2 - 70, 90, Fade(COLOR_MARCO, a));
    const char *gracias = "Gracias por jugar";
    texto_dibujar(gracias, ancho / 2 - texto_medir(gracias, 26) / 2, alto / 2 + 40, 26, Fade(RAYWHITE, a));
}


// 5.- LAS DOS CINEMATICAS
static const Cuadro INICIO[] = {
    {"Un dia, el heroe iba por el camino...", escena_camino, EXPRESION_SERIA, EXPRESION_SERIA},
    {"...y se topo con un brujo.", escena_encuentro, EXPRESION_SERIA, EXPRESION_SERIA},
    {"Que la mala suerte te siga a donde vayas!", escena_maldicion, EXPRESION_SERIA, EXPRESION_ENOJADA},
    {"Y le puso la mascara de la mala suerte.", escena_mascara, EXPRESION_TRISTE, EXPRESION_FELIZ},
    {"Desde entonces, la desgracia lo siguio.", escena_lluvia, EXPRESION_TRISTE, EXPRESION_SERIA},
    {"A donde iba, algo salia mal.", escena_rayo, EXPRESION_TRISTE, EXPRESION_SERIA},
    {"Cansado de su mala suerte...", escena_noche, EXPRESION_ENOJADA, EXPRESION_SERIA},
    {"...decidio ir por el brujo.", escena_partida, EXPRESION_ENOJADA, EXPRESION_SERIA}
};

static const Cuadro FINAL[] = {
    {"El brujo cayo.", escena_derrota, EXPRESION_FELIZ, EXPRESION_TRISTE},
    {"La mascara se rompio.", escena_rompe, EXPRESION_FELIZ, EXPRESION_TRISTE},
    {"Y la buena suerte volvio.", escena_sol, EXPRESION_SERIA, EXPRESION_SERIA},
    {"", escena_fin, EXPRESION_SERIA, EXPRESION_SERIA}
};


// 6.- CARGAR, EMPEZAR, ACTUALIZAR Y DIBUJAR
void cinematica_cargar(Rostro *heroe, Rostro *cara_brujo)
{
    mascara = heroe;
    brujo = cara_brujo;
    for (int i = 0; i < CUADROS_POR_PAGINA; i++)
    {
        lienzos[i] = LoadRenderTexture((int)MARCOS[i].width, (int)MARCOS[i].height);
    }
    tex_pasto = generar_textura(64, pixel_pasto);
    tex_tierra = generar_textura(64, pixel_tierra);
    tex_piedra = generar_textura(64, pixel_piedra);
    tex_hojas = generar_textura(64, pixel_hojas);
    tex_madera = generar_textura(64, pixel_madera);
}

void cinematica_descargar(void)
{
    for (int i = 0; i < CUADROS_POR_PAGINA; i++) UnloadRenderTexture(lienzos[i]);
    UnloadTexture(tex_pasto);
    UnloadTexture(tex_tierra);
    UnloadTexture(tex_piedra);
    UnloadTexture(tex_hojas);
    UnloadTexture(tex_madera);
}

static void poner_caras(void)
{
    rostro_poner_expresion(mascara, cuadros[actual].cara_heroe);
    rostro_poner_expresion(brujo, cuadros[actual].cara_brujo);
}

//Desde el primer cuadro (para empezar y para R: reiniciar)
static void desde_el_principio(void)
{
    actual = 0;
    tiempo_cuadro = 0.0f;
    tiempo = 0.0f;
    aparecio[0] = 0.0f;
    pausa = 0;
    poner_caras();
}

void cinematica_empezar(int final)
{
    cuadros = final ? FINAL : INICIO;
    num_cuadros = final ? 4 : 8;
    luz_guardar(); //cada cuadro pone sus luces, al final se regresan las del mapa
    desde_el_principio();
}

//Al terminar: las luces y las caras como estaban
static int terminar(void)
{
    luz_restaurar();
    rostro_poner_expresion(mascara, EXPRESION_SERIA);
    rostro_poner_expresion(brujo, EXPRESION_SERIA);
    return 1;
}

//P: pausa, R: reiniciar, Esc: salir, Enter: siguiente cuadro
int cinematica_actualizar(float dt)
{
    if (IsKeyPressed(KEY_ESCAPE)) return terminar();
    if (IsKeyPressed(KEY_R))
    {
        desde_el_principio();
        return 0;
    }
    if (IsKeyPressed(KEY_P)) pausa = !pausa;
    if (pausa) return 0; //todo se queda quieto

    tiempo += dt;
    tiempo_cuadro += dt;
    rostro_actualizar(mascara, dt);
    rostro_actualizar(brujo, dt);

    if (tiempo_cuadro >= SEG_POR_CUADRO || IsKeyPressed(KEY_ENTER))
    {
        if (actual + 1 >= num_cuadros) return terminar(); //era el ultimo
        actual++;
        tiempo_cuadro = 0.0f;
        aparecio[actual] = tiempo;
        poner_caras();
    }
    return 0;
}

void cinematica_dibujar(void)
{
    ClearBackground(COLOR_PAGINA);
    int primero = (actual / CUADROS_POR_PAGINA) * CUADROS_POR_PAGINA; //primer cuadro de la pagina

    for (int i = primero; i <= actual; i++)
    {
        int lugar = i - primero;
        Rectangle m = MARCOS[lugar];
        float t = tiempo - aparecio[i];
        float entrada = fminf(t / ENTRADA, 1.0f); //0 a 1 mientras aparece

        //Solo el cuadro actual se dibuja en su textura (se mueve). Los anteriores se quedan como estaban, como en un comic
        if (i == actual)
        {
            BeginTextureMode(lienzos[lugar]);
                ClearBackground(BLACK);
                cuadros[i].escena(t, (int)m.width, (int)m.height);
            EndTextureMode();
        }

        //La textura en la pagina (baja un poquito mientras aparece). El alto va negativo porque la textura sale de cabeza
        Rectangle origen = {0, 0, m.width, -m.height};
        Rectangle destino = {m.x, m.y - 20.0f * (1.0f - entrada), m.width, m.height};
        DrawTexturePro(lienzos[lugar].texture, origen, destino, (Vector2){0, 0}, 0.0f, Fade(WHITE, entrada));
        DrawRectangleLinesEx(destino, 4, Fade(COLOR_MARCO, entrada));

        //El texto sale letra por letra en un globo arriba a la izquierda
        if (cuadros[i].texto[0] != '\0' && entrada >= 1.0f)
        {
            int letras = (int)((t - ENTRADA) * LETRAS_POR_SEG);
            const char *texto = TextSubtext(cuadros[i].texto, 0, letras);
            int ancho = texto_medir(cuadros[i].texto, 22) + 24;
            DrawRectangle((int)m.x + 12, (int)m.y + 12, ancho, 36, COLOR_GLOBO);
            DrawRectangleLines((int)m.x + 12, (int)m.y + 12, ancho, 36, BLACK);
            texto_dibujar(texto, (int)m.x + 24, (int)m.y + 20, 22, BLACK);
        }
    }

    const char *ayuda = "P: pausa   Enter: siguiente";
    texto_dibujar(ayuda, 1280 / 2 - texto_medir(ayuda, 20) / 2, 680, 20, GRAY);

    if (pausa)
    {
        DrawRectangle(0, 0, 1280, 720, Fade(BLACK, 0.6f));
        texto_dibujar("PAUSA", 1280 / 2 - texto_medir("PAUSA", 60) / 2, 290, 60, COLOR_MARCO);
        const char *opciones = "P: reanudar   R: reiniciar   Esc: salir";
        texto_dibujar(opciones, 1280 / 2 - texto_medir(opciones, 26) / 2, 370, 26, RAYWHITE);
    }
}
