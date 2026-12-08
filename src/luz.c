#include "luz.h"
#include "rlgl.h"
#include <math.h>

//Materiales: ambiente, difusa, especular, brillo
const MaterialLuz MAT_ACERO   = {1.0f, 0.80f, 0.60f, 24.0f}; //metal pulido: brillo fuerte y chiquito
const MaterialLuz MAT_MALLA   = {1.0f, 0.80f, 0.30f, 12.0f}; //metal con anillos: brilla menos
const MaterialLuz MAT_TELA    = {1.0f, 0.90f, 0.00f, 1.0f}; //la tela no brilla
const MaterialLuz MAT_CUERO   = {1.0f, 0.85f, 0.15f, 6.0f};
const MaterialLuz MAT_PIEDRA  = {1.0f, 0.90f, 0.05f, 4.0f};
const MaterialLuz MAT_PASTO   = {1.0f, 0.90f, 0.00f, 1.0f};
const MaterialLuz MAT_MASCARA = {1.0f, 0.85f, 0.45f, 32.0f}; //como porcelana

//Una luz con direccion (el sol) o con posicion (una antorcha)
typedef struct Luz
{
    Vector3 vector; //sol: de donde viene (normalizado). Antorcha: su posicion
    Color color;
    float intensidad;
    float alcance; //solo la antorcha: a esta distancia ya no ilumina
} Luz;

//Las luces del mapa
static float ambiente = 0.35f;
static Luz sol = {{0.0f, 1.0f, 0.0f}, {255, 255, 255, 255}, 0.8f, 0.0f};
static Luz antorchas[MAX_ANTORCHAS]; //arreglo fijo: cada nivel pone las suyas
static float base_antorcha[MAX_ANTORCHAS]; //intensidad sin parpadeo
static int num_antorchas = 0;
static Vector3 hacia_camara = {0.577f, 0.577f, 0.577f};

//Las del retrato (fijas: de frente, arriba a la izquierda, sin antorcha)
static const Luz SOL_RETRATO = {{-0.42f, 0.55f, 0.72f}, {255, 255, 255, 255}, 0.8f, 0.0f};
static int en_retrato = 0;


//1.- Configuracion

static Vector3 normalizar(Vector3 v)
{
    float largo = sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
    if (largo < 1e-9f) return v;
    return (Vector3){v.x / largo, v.y / largo, v.z / largo};
}

static float punto(Vector3 a, Vector3 b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

void luz_poner_ambiente(float valor)
{
    ambiente = valor;
}

void luz_poner_sol(Vector3 direccion, Color color, float intensidad)
{
    sol.vector = normalizar(direccion); //se normaliza aqui para que en main se pueda poner cualquier vector
    sol.color = color;
    sol.intensidad = intensidad;
}

void luz_quitar_antorchas(void)
{
    num_antorchas = 0;
}

void luz_agregar_antorcha(Vector3 pos, Color color, float intensidad, float alcance)
{
    if (num_antorchas >= MAX_ANTORCHAS) return;
    Luz *a = &antorchas[num_antorchas];
    a->vector = pos;
    a->color = color;
    a->intensidad = intensidad;
    a->alcance = alcance;
    base_antorcha[num_antorchas] = intensidad;
    num_antorchas++;
}

//Cada antorcha parpadea con dos senos; el desfase i hace que no parpadeen todas igual
void luz_parpadear_antorchas(float t)
{
    for (int i = 0; i < num_antorchas; i++)
    {
        float parpadeo = 0.85f + 0.15f * sinf(t * 13.0f + i * 1.7f) * sinf(t * 7.3f + i * 0.9f);
        antorchas[i].intensidad = base_antorcha[i] * parpadeo;
    }
}

void luz_poner_camara(Vector3 direccion)
{
    hacia_camara = normalizar(direccion);
}

//Copia de las luces mientras dura la cinematica
static float ambiente_guardado;
static Luz sol_guardado;
static Luz antorchas_guardadas[MAX_ANTORCHAS];
static float base_guardada[MAX_ANTORCHAS];
static int num_guardadas;
static Vector3 camara_guardada;

void luz_guardar(void)
{
    ambiente_guardado = ambiente;
    sol_guardado = sol;
    num_guardadas = num_antorchas;
    for (int i = 0; i < num_antorchas; i++)
    {
        antorchas_guardadas[i] = antorchas[i];
        base_guardada[i] = base_antorcha[i];
    }
    camara_guardada = hacia_camara;
}

void luz_restaurar(void)
{
    ambiente = ambiente_guardado;
    sol = sol_guardado;
    num_antorchas = num_guardadas;
    for (int i = 0; i < num_guardadas; i++)
    {
        antorchas[i] = antorchas_guardadas[i];
        base_antorcha[i] = base_guardada[i];
    }
    hacia_camara = camara_guardada;
}

void luz_empezar_retrato(void)
{
    en_retrato = 1;
}

void luz_terminar_retrato(void)
{
    en_retrato = 0;
}


//2.- El calculo de la luz (Blinn-Phong)

//Suma lo que aporta una luz: difusa (n . L) y especular (n . H, con H = mitad entre la luz y la camara)
static void sumar_luz(Luz l, Vector3 L, float fuerza, Vector3 n, Vector3 V, MaterialLuz m, float dif[3], float esp[3])
{
    float d = punto(n, L);
    if (d <= 0.0f || fuerza <= 0.0f) return; //la luz le pega por detras: no aporta nada

    float s = 0.0f;
    if (m.especular > 0.0f)
    {
        Vector3 H = normalizar((Vector3){L.x + V.x, L.y + V.y, L.z + V.z});
        float nh = punto(n, H);
        if (nh > 0.0f) s = m.especular * powf(nh, m.brillo);
    }

    float c[3] = {l.color.r / 255.0f, l.color.g / 255.0f, l.color.b / 255.0f};
    for (int k = 0; k < 3; k++)
    {
        dif[k] += c[k] * fuerza * m.difusa * d;
        esp[k] += c[k] * fuerza * s;
    }
}

//p y n ya en el mundo
static Color luz_mundo(Vector3 p, Vector3 n, MaterialLuz m, Color base)
{
    float dif[3] = {ambiente * m.ambiente, ambiente * m.ambiente, ambiente * m.ambiente};
    float esp[3] = {0, 0, 0};

    if (en_retrato)
    {
        dif[0] = dif[1] = dif[2] = 0.35f * m.ambiente;
        sumar_luz(SOL_RETRATO, normalizar(SOL_RETRATO.vector), SOL_RETRATO.intensidad, n, (Vector3){0, 0, 1}, m, dif, esp);
    }
    else
    {
        sumar_luz(sol, sol.vector, sol.intensidad, n, hacia_camara, m, dif, esp);

        //Las antorchas: entre mas lejos, menos ilumina (atenuacion cuadratica hasta llegar al alcance)
        for (int i = 0; i < num_antorchas; i++)
        {
            Luz a = antorchas[i];
            Vector3 v = {a.vector.x - p.x, a.vector.y - p.y, a.vector.z - p.z};
            float dist = sqrtf(punto(v, v));
            if (dist < a.alcance && dist > 1e-6f)
            {
                float k = 1.0f - dist / a.alcance;
                Vector3 L = {v.x / dist, v.y / dist, v.z / dist};
                sumar_luz(a, L, a.intensidad * k * k, n, hacia_camara, m, dif, esp);
            }
        }
    }

    float base_c[3] = {(float)base.r, (float)base.g, (float)base.b};
    unsigned char final[3];
    for (int k = 0; k < 3; k++)
    {
        float v = base_c[k] * dif[k] + 255.0f * esp[k]; //el brillo se suma (es el reflejo de la luz, no del color)
        if (v > 255.0f) v = 255.0f;
        final[k] = (unsigned char)v;
    }
    return (Color){final[0], final[1], final[2], base.a};
}

//Lo mismo que luz_local pero con la matriz ya leida (asi una caja la lee una vez y no en cada vertice)
static Color luz_con_matriz(Matrix t, Vector3 p, Vector3 n, MaterialLuz m, Color base)
{

    //El punto se transforma completo (rotacion + traslacion)
    Vector3 pm = {t.m0 * p.x + t.m4 * p.y + t.m8 * p.z + t.m12,
                  t.m1 * p.x + t.m5 * p.y + t.m9 * p.z + t.m13,
                  t.m2 * p.x + t.m6 * p.y + t.m10 * p.z + t.m14};

    //La normal es una direccion: solo se rota (sin traslacion) y se vuelve a normalizar
    Vector3 nm = normalizar((Vector3){t.m0 * n.x + t.m4 * n.y + t.m8 * n.z,
                                      t.m1 * n.x + t.m5 * n.y + t.m9 * n.z,
                                      t.m2 * n.x + t.m6 * n.y + t.m10 * n.z});

    return luz_mundo(pm, nm, m, base);
}

Color luz_local(Vector3 p, Vector3 n, MaterialLuz m, Color base)
{
    //La matriz acumulada (rlPushMatrix, rlTranslatef, rlRotatef...). Es la misma que usa rlVertex3f
    return luz_con_matriz(rlGetMatrixTransform(), p, n, m, base);
}


//3.- Piezas con luz

//rlSetTexture(0) no basta: si el dibujo anterior tambien era de triangulos, rlgl lo junta en el mismo lote
//y se queda con la textura de antes. Con el id de la textura blanca por defecto si se separa
static void usar_textura(Texture2D tex)
{
    rlSetTexture(tex.id != 0 ? tex.id : rlGetTextureIdDefault());
}

static void poner_color(Color c)
{
    rlColor4ub(c.r, c.g, c.b, c.a);
}

#define MAX_BALDOSAS 64 //una cara se parte en maximo 64 x 64 baldosas

//Una cara de la caja. Se parte en baldosas de 1x1 (asi en un muro largo la textura se repite y la antorcha
//ilumina solo la parte cercana). La luz se calcula en cada esquina y OpenGL mezcla los colores (Gouraud)
static void cara(Matrix t, Vector3 o, Vector3 du, Vector3 dv, Vector3 n, Color color, MaterialLuz m, float baldosa)
{
    static Color esquinas[(MAX_BALDOSAS + 1) * (MAX_BALDOSAS + 1)]; //static: no se crea en cada llamada

    int nu = (int)ceilf(sqrtf(punto(du, du)) / baldosa - 0.01f);
    int nv = (int)ceilf(sqrtf(punto(dv, dv)) / baldosa - 0.01f);
    if (nu < 1) nu = 1;
    if (nv < 1) nv = 1;
    if (nu > MAX_BALDOSAS) nu = MAX_BALDOSAS;
    if (nv > MAX_BALDOSAS) nv = MAX_BALDOSAS;

    //Primero la luz de cada esquina de la rejilla (cada esquina la comparten hasta 4 baldosas, se calcula una vez)
    for (int i = 0; i <= nu; i++)
    {
        for (int j = 0; j <= nv; j++)
        {
            float u = (float)i / nu, v = (float)j / nv;
            Vector3 p = {o.x + du.x * u + dv.x * v, o.y + du.y * u + dv.y * v, o.z + du.z * u + dv.z * v};
            esquinas[i * (nv + 1) + j] = luz_con_matriz(t, p, n, m, color);
        }
    }

    //Luego las baldosas, cada una con la textura completa
    for (int i = 0; i < nu; i++)
    {
        for (int j = 0; j < nv; j++)
        {
            int ci[4] = {i, i + 1, i + 1, i}; //columna y fila de cada esquina de la baldosa
            int cj[4] = {j, j, j + 1, j + 1};
            float tu[4] = {0, 1, 1, 0};
            float tv[4] = {1, 1, 0, 0};

            int orden[6] = {0, 1, 2, 0, 2, 3};
            for (int k = 0; k < 6; k++)
            {
                int q = orden[k];
                float u = (float)ci[q] / nu, v = (float)cj[q] / nv;
                poner_color(esquinas[ci[q] * (nv + 1) + cj[q]]);
                rlTexCoord2f(tu[q], tv[q]);
                rlVertex3f(o.x + du.x * u + dv.x * v, o.y + du.y * u + dv.y * v, o.z + du.z * u + dv.z * v);
            }
        }
    }
}

//Caja con textura (raylib 6 ya no trae DrawCubeTexture, entonces la hacemos con rlgl, cara por cara).
//baldosa = cada cuanto se parte cada cara (1 = baldosas de 1x1; el fondo usa mas grandes para ir mas rapido)
void luz_caja_baldosa(Vector3 c, Vector3 t, Texture2D tex, Color color, MaterialLuz m, float baldosa)
{
    float x0 = c.x - t.x / 2, x1 = c.x + t.x / 2;
    float y0 = c.y - t.y / 2, y1 = c.y + t.y / 2;
    float z0 = c.z - t.z / 2, z1 = c.z + t.z / 2;

    rlPushMatrix(); //asegura que rlGetMatrixTransform tenga la matriz correcta aunque nos llamen sin push
    Matrix mt = rlGetMatrixTransform();
    usar_textura(tex); //con 0 se usa la textura blanca (color solido)
    rlBegin(RL_TRIANGLES);
        cara(mt, (Vector3){x0, y0, z1}, (Vector3){t.x, 0, 0},  (Vector3){0, t.y, 0},  (Vector3){0, 0, 1},  color, m, baldosa); //frente
        cara(mt, (Vector3){x1, y0, z0}, (Vector3){-t.x, 0, 0}, (Vector3){0, t.y, 0},  (Vector3){0, 0, -1}, color, m, baldosa); //atras
        cara(mt, (Vector3){x1, y0, z1}, (Vector3){0, 0, -t.z}, (Vector3){0, t.y, 0},  (Vector3){1, 0, 0},  color, m, baldosa); //derecha
        cara(mt, (Vector3){x0, y0, z0}, (Vector3){0, 0, t.z},  (Vector3){0, t.y, 0},  (Vector3){-1, 0, 0}, color, m, baldosa); //izquierda
        cara(mt, (Vector3){x0, y1, z1}, (Vector3){t.x, 0, 0},  (Vector3){0, 0, -t.z}, (Vector3){0, 1, 0},  color, m, baldosa); //arriba
        cara(mt, (Vector3){x0, y0, z0}, (Vector3){t.x, 0, 0},  (Vector3){0, 0, t.z},  (Vector3){0, -1, 0}, color, m, baldosa); //abajo
    rlEnd();
    rlSetTexture(rlGetTextureIdDefault()); //regresa a la blanca para lo que se dibuje despues
    rlPopMatrix();
}

void luz_caja(Vector3 c, Vector3 t, Texture2D tex, Color color, MaterialLuz m)
{
    luz_caja_baldosa(c, t, tex, color, m, 1.0f);
}

//Elipsoide con textura y luz por cara. Se arma con paralelos y meridianos (como un globo terraqueo)
void luz_esfera(Vector3 c, Vector3 r, Texture2D tex, Color color, MaterialLuz m)
{
    const int PARALELOS = 10, MERIDIANOS = 14;

    rlPushMatrix();
    usar_textura(tex);
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < PARALELOS; i++)
    {
        float a0 = PI * i / PARALELOS - PI / 2, a1 = PI * (i + 1) / PARALELOS - PI / 2; //latitud de -90 a 90
        for (int j = 0; j < MERIDIANOS; j++)
        {
            float b0 = 2 * PI * j / MERIDIANOS, b1 = 2 * PI * (j + 1) / MERIDIANOS; //longitud de 0 a 360

            //Las 4 esquinas en una esfera de radio 1
            Vector3 p[4] = {
                {cosf(a0) * sinf(b0), sinf(a0), cosf(a0) * cosf(b0)},
                {cosf(a0) * sinf(b1), sinf(a0), cosf(a0) * cosf(b1)},
                {cosf(a1) * sinf(b1), sinf(a1), cosf(a1) * cosf(b1)},
                {cosf(a1) * sinf(b0), sinf(a1), cosf(a1) * cosf(b0)}
            };

            //Normal del pedazo: la direccion de su centro, dividida entre el radio (asi sirve tambien para elipsoides)
            float am = (a0 + a1) / 2, bm = (b0 + b1) / 2;
            Vector3 dir = {cosf(am) * sinf(bm), sinf(am), cosf(am) * cosf(bm)};
            Vector3 n = {dir.x / r.x, dir.y / r.y, dir.z / r.z};
            Vector3 centro = {c.x + dir.x * r.x, c.y + dir.y * r.y, c.z + dir.z * r.z};
            poner_color(luz_local(centro, n, m, color));

            float u[4] = {(float)j / MERIDIANOS, (float)(j + 1) / MERIDIANOS, (float)(j + 1) / MERIDIANOS, (float)j / MERIDIANOS};
            float v[4] = {1.0f - (float)i / PARALELOS, 1.0f - (float)i / PARALELOS, 1.0f - (float)(i + 1) / PARALELOS, 1.0f - (float)(i + 1) / PARALELOS};
            int orden[6] = {0, 1, 2, 0, 2, 3};
            for (int k = 0; k < 6; k++)
            {
                int q = orden[k];
                rlTexCoord2f(u[q], v[q]);
                rlVertex3f(c.x + p[q].x * r.x, c.y + p[q].y * r.y, c.z + p[q].z * r.z);
            }
        }
    }
    rlEnd();
    rlSetTexture(rlGetTextureIdDefault()); //regresa a la blanca para lo que se dibuje despues
    rlPopMatrix();
}


//Cilindro (o cono si radio_arriba es 0) con textura y luz por vertice. base = centro de la tapa de abajo
void luz_cilindro(Vector3 base, float radio_abajo, float radio_arriba, float alto, Texture2D tex, Color color, MaterialLuz m)
{
    const int LADOS = 14;
    float inclinacion = (radio_abajo - radio_arriba) / alto; //en un cono la normal apunta un poco hacia arriba

    rlPushMatrix();
    Matrix mt = rlGetMatrixTransform();
    usar_textura(tex);
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < LADOS; i++)
    {
        float a0 = 2 * PI * i / LADOS, a1 = 2 * PI * (i + 1) / LADOS;
        Vector3 p[4] = {
            {base.x + cosf(a0) * radio_abajo, base.y, base.z + sinf(a0) * radio_abajo},
            {base.x + cosf(a1) * radio_abajo, base.y, base.z + sinf(a1) * radio_abajo},
            {base.x + cosf(a1) * radio_arriba, base.y + alto, base.z + sinf(a1) * radio_arriba},
            {base.x + cosf(a0) * radio_arriba, base.y + alto, base.z + sinf(a0) * radio_arriba}
        };
        Vector3 n0 = {cosf(a0), inclinacion, sinf(a0)}, n1 = {cosf(a1), inclinacion, sinf(a1)};
        Color c[4] = {luz_con_matriz(mt, p[0], n0, m, color), luz_con_matriz(mt, p[1], n1, m, color),
                      luz_con_matriz(mt, p[2], n1, m, color), luz_con_matriz(mt, p[3], n0, m, color)};
        float u0 = (float)i / LADOS, u1 = (float)(i + 1) / LADOS;
        float tu[4] = {u0, u1, u1, u0};
        float tv[4] = {1, 1, 0, 0};
        int orden[6] = {0, 1, 2, 0, 2, 3};
        for (int k = 0; k < 6; k++)
        {
            int q = orden[k];
            poner_color(c[q]);
            rlTexCoord2f(tu[q], tv[q]);
            rlVertex3f(p[q].x, p[q].y, p[q].z);
        }

        //Tapa de arriba (si no es cono)
        if (radio_arriba > 0.0f)
        {
            Vector3 centro = {base.x, base.y + alto, base.z};
            poner_color(luz_con_matriz(mt, centro, (Vector3){0, 1, 0}, m, color));
            rlTexCoord2f(0.5f, 0.5f); rlVertex3f(centro.x, centro.y, centro.z);
            rlTexCoord2f(0.5f + cosf(a1) * 0.5f, 0.5f + sinf(a1) * 0.5f); rlVertex3f(p[2].x, p[2].y, p[2].z);
            rlTexCoord2f(0.5f + cosf(a0) * 0.5f, 0.5f + sinf(a0) * 0.5f); rlVertex3f(p[3].x, p[3].y, p[3].z);
        }
    }
    rlEnd();
    rlSetTexture(rlGetTextureIdDefault());
    rlPopMatrix();
}


//4.- Texturas procedurales

float ruido(int x, int y)
{
    unsigned int h = (unsigned int)x * 374761393u + (unsigned int)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 255) / 255.0f;
}

Color multiplicar_color(Color c, float k)
{
    float r = c.r * k, g = c.g * k, b = c.b * k;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (Color){(unsigned char)r, (unsigned char)g, (unsigned char)b, 255};
}

Texture2D generar_textura(int tam, Color (*pixel)(int i, int j))
{
    Image img = GenImageColor(tam, tam, BLACK);
    Color *pixeles = (Color *)img.data;
    for (int i = 0; i < tam; i++)
    {
        for (int j = 0; j < tam; j++)
        {
            pixeles[i * tam + j] = pixel(i, j);
        }
    }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img); //la imagen ya se copio a la tarjeta de video
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    return tex;
}
