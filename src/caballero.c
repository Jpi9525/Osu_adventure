#include "caballero.h"
#include "rlgl.h"
#include <math.h>

#define TEX_CAB 64 //tamaño de las texturas del caballero (64x64 pixeles)

//La luz del mapa: viene de arriba y un poco del lado de la camara (vector normalizado, en el mundo)
static const Vector3 LUZ_MAPA = {0.115f, 0.811f, 0.573f};

static Texture2D tex_armadura; //placas de acero con remaches
static Texture2D tex_capa; //tela roja con pliegues y orilla dorada
static Texture2D tex_cuero; //cinturon, guantes y botas
static Texture2D tex_malla; //la cota de malla de la cofia (anillos de metal)


//1.- Texturas procedurales

//Ruido: un numero "al azar" entre 0 y 1 que siempre es el mismo para el mismo pixel
static float ruido(int x, int y)
{
    unsigned int h = (unsigned int)x * 374761393u + (unsigned int)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 255) / 255.0f;
}

static Color multiplicar(Color c, float k)
{
    float r = c.r * k, g = c.g * k, b = c.b * k;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (Color){(unsigned char)r, (unsigned char)g, (unsigned char)b, 255};
}

//Acero: mas claro arriba, con uniones entre placas cada 21 pixeles y remaches en las esquinas
static Color pixel_armadura(int i, int j)
{
    float k = 1.1f - 0.25f * i / (TEX_CAB - 1);
    int fila = i % 21;
    if (fila == 0 || fila == 1) k *= 0.6f; //la union entre dos placas
    else if (fila == 2) k *= 1.2f; //el borde de la placa de abajo brilla

    int filas_remache[3] = {10, 31, 52};
    int cols_remache[2] = {6, 57};
    for (int a = 0; a < 3; a++)
    {
        for (int b = 0; b < 2; b++)
        {
            float dx = (float)(j - cols_remache[b]), dy = (float)(i - filas_remache[a]);
            float d = sqrtf(dx * dx + dy * dy);
            if (d < 2.2f) k *= 1.35f; //la cabeza del remache
            else if (d < 3.2f) k *= 0.55f; //su sombra
        }
    }

    k *= 0.94f + 0.12f * ruido(i, j);
    return multiplicar((Color){150, 155, 168, 255}, k);
}

//Tela: pliegues verticales con un seno, tejido de cuadritos y una orilla dorada abajo
static Color pixel_capa(int i, int j)
{
    if (i == 56) return (Color){70, 40, 20, 255}; //linea que separa la orilla
    if (i > 56) return multiplicar((Color){200, 160, 60, 255}, 0.85f + 0.3f * ruido(i, j));

    float k = 0.8f + 0.2f * sinf(j * 0.35f);
    if ((i + j) % 2) k *= 0.95f;
    k *= 0.93f + 0.14f * ruido(i, j);
    return multiplicar((Color){150, 28, 34, 255}, k);
}

//Cuero: cafe con manchas y una costura punteada arriba y abajo
static Color pixel_cuero(int i, int j)
{
    if ((i == 4 || i == 59) && j % 6 < 3) return (Color){170, 130, 90, 255};
    float k = 0.85f + 0.3f * ruido(i, j) * ruido(j + 7, i + 3);
    return multiplicar((Color){110, 72, 42, 255}, k);
}

//Cota de malla: anillos chiquitos (cada 4 pixeles) desfasados una fila si y una no
static Color pixel_malla(int i, int j)
{
    int desfase = ((i / 4) % 2) * 2;
    int x = (j + desfase) % 4, y = i % 4;
    float k = 1.0f;
    if (x == 0 || y == 0) k = 0.55f; //hueco entre anillos
    else if (x == 1 && y == 1) k = 1.3f; //brillo del anillo
    k *= 0.9f + 0.2f * ruido(i, j);
    return multiplicar((Color){95, 100, 114, 255}, k);
}

static Texture2D generar(Color (*pixel)(int, int))
{
    Image img = GenImageColor(TEX_CAB, TEX_CAB, BLACK);
    Color *pixeles = (Color *)img.data;
    for (int i = 0; i < TEX_CAB; i++)
    {
        for (int j = 0; j < TEX_CAB; j++)
        {
            pixeles[i * TEX_CAB + j] = pixel(i, j);
        }
    }
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    return tex;
}

void caballero_cargar(void)
{
    tex_armadura = generar(pixel_armadura); //se manda la funcion como parametro (puntero a funcion)
    tex_capa = generar(pixel_capa);
    tex_cuero = generar(pixel_cuero);
    tex_malla = generar(pixel_malla);
}

void caballero_descargar(void)
{
    UnloadTexture(tex_armadura);
    UnloadTexture(tex_capa);
    UnloadTexture(tex_cuero);
    UnloadTexture(tex_malla);
}


//2.- Iluminacion y piezas basicas

//Que tan iluminada esta una cara. La normal viene en coordenadas de la pieza, entonces primero
//la pasamos al mundo con la matriz acumulada (la que armaron los rlPushMatrix/rlRotatef de arriba)
static float luz_de(Vector3 n)
{
    Matrix m = rlGetMatrixTransform();
    Vector3 w = {m.m0 * n.x + m.m4 * n.y + m.m8 * n.z,
                 m.m1 * n.x + m.m5 * n.y + m.m9 * n.z,
                 m.m2 * n.x + m.m6 * n.y + m.m10 * n.z}; //solo la rotacion, sin la traslacion
    float largo = sqrtf(w.x * w.x + w.y * w.y + w.z * w.z);
    if (largo > 1e-9f) { w.x /= largo; w.y /= largo; w.z /= largo; }

    float difusa = w.x * LUZ_MAPA.x + w.y * LUZ_MAPA.y + w.z * LUZ_MAPA.z;
    if (difusa < 0.0f) difusa = 0.0f;
    float luz = 0.42f + 0.7f * difusa; //ambiente + difusa
    return luz > 1.0f ? 1.0f : luz;
}

static void color_con_luz(Color c, float luz)
{
    rlColor4ub((unsigned char)(c.r * luz), (unsigned char)(c.g * luz), (unsigned char)(c.b * luz), 255);
}

//Un cuadro (dos triangulos) con la textura completa de esquina a esquina
static void cuadro(Vector3 n, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color col)
{
    color_con_luz(col, luz_de(n));
    rlTexCoord2f(0, 1); rlVertex3f(a.x, a.y, a.z);
    rlTexCoord2f(1, 1); rlVertex3f(b.x, b.y, b.z);
    rlTexCoord2f(1, 0); rlVertex3f(c.x, c.y, c.z);
    rlTexCoord2f(0, 1); rlVertex3f(a.x, a.y, a.z);
    rlTexCoord2f(1, 0); rlVertex3f(c.x, c.y, c.z);
    rlTexCoord2f(0, 0); rlVertex3f(d.x, d.y, d.z);
}

//Caja con textura (raylib 6 ya no trae DrawCubeTexture, entonces la hacemos con rlgl, cara por cara)
static void caja(Vector3 c, Vector3 t, Texture2D tex, Color col)
{
    float x0 = c.x - t.x / 2, x1 = c.x + t.x / 2;
    float y0 = c.y - t.y / 2, y1 = c.y + t.y / 2;
    float z0 = c.z - t.z / 2, z1 = c.z + t.z / 2;

    rlSetTexture(tex.id);
    rlBegin(RL_TRIANGLES);
        cuadro((Vector3){0, 0, 1},  (Vector3){x0, y0, z1}, (Vector3){x1, y0, z1}, (Vector3){x1, y1, z1}, (Vector3){x0, y1, z1}, col); //frente
        cuadro((Vector3){0, 0, -1}, (Vector3){x1, y0, z0}, (Vector3){x0, y0, z0}, (Vector3){x0, y1, z0}, (Vector3){x1, y1, z0}, col); //atras
        cuadro((Vector3){1, 0, 0},  (Vector3){x1, y0, z1}, (Vector3){x1, y0, z0}, (Vector3){x1, y1, z0}, (Vector3){x1, y1, z1}, col); //derecha
        cuadro((Vector3){-1, 0, 0}, (Vector3){x0, y0, z0}, (Vector3){x0, y0, z1}, (Vector3){x0, y1, z1}, (Vector3){x0, y1, z0}, col); //izquierda
        cuadro((Vector3){0, 1, 0},  (Vector3){x0, y1, z1}, (Vector3){x1, y1, z1}, (Vector3){x1, y1, z0}, (Vector3){x0, y1, z0}, col); //arriba
        cuadro((Vector3){0, -1, 0}, (Vector3){x0, y0, z0}, (Vector3){x1, y0, z0}, (Vector3){x1, y0, z1}, (Vector3){x0, y0, z1}, col); //abajo
    rlEnd();
    rlSetTexture(0);
}

//Elipsoide con textura e iluminacion por cara. Se arma con paralelos y meridianos (como un globo terraqueo)
static void esfera(Vector3 c, Vector3 r, Texture2D tex, Color col)
{
    const int PARALELOS = 10, MERIDIANOS = 14;

    rlSetTexture(tex.id);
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
            Vector3 n = {cosf(am) * sinf(bm) / r.x, sinf(am) / r.y, cosf(am) * cosf(bm) / r.z};
            color_con_luz(col, luz_de(n));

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
    rlSetTexture(0);
}


//3.- Animacion

void caballero_reiniciar(AnimCaballero *a)
{
    a->giro = 45.0f; //la camara esta en (+x, +z), asi que 45 grados es mirando hacia ella
    a->fase = 0.0f;
    a->caminar = 0.0f;
    a->tiempo = 0.0f;
}

void caballero_animar(AnimCaballero *a, float mov_x, float mov_z, float dt)
{
    a->tiempo += dt;
    int se_mueve = (mov_x != 0.0f || mov_z != 0.0f);

    if (se_mueve)
    {
        //atan2 da el angulo de la direccion. Giramos por el camino mas corto (nunca mas de 180 grados)
        float objetivo = atan2f(mov_x, mov_z) * RAD2DEG;
        float diferencia = fmodf(objetivo - a->giro + 540.0f, 360.0f) - 180.0f;
        float t = 12.0f * dt;
        if (t > 1.0f) t = 1.0f;
        a->giro += diferencia * t;
        a->giro = fmodf(a->giro + 360.0f, 360.0f); //lo dejamos entre 0 y 360
    }

    //caminar se acerca a 1 o a 0 poco a poco (lerp), asi pasa suave de quieto a caminando
    float t = 8.0f * dt;
    if (t > 1.0f) t = 1.0f;
    a->caminar += ((se_mueve ? 1.0f : 0.0f) - a->caminar) * t;

    a->fase += 11.0f * dt * a->caminar; //entre mas camina, mas rapido se mueven las piernas
}


//4.- Dibujo (la jerarquia)

//Una pierna: el muslo gira en la cadera y la espinilla gira en la rodilla
static void dibujar_pierna(float lado, float angulo, float rodilla)
{
    rlPushMatrix();
        rlTranslatef(0.12f * lado, 0.0f, 0.0f); //la cadera de este lado
        rlRotatef(-angulo, 1, 0, 0); //negativo = la pierna va hacia adelante
        caja((Vector3){0, -0.17f, 0}, (Vector3){0.17f, 0.36f, 0.19f}, tex_armadura, WHITE); //muslo

        rlPushMatrix();
            rlTranslatef(0.0f, -0.34f, 0.0f); //la rodilla
            rlRotatef(rodilla, 1, 0, 0); //positivo = la espinilla se dobla hacia atras
            esfera((Vector3){0, 0, 0.02f}, (Vector3){0.09f, 0.07f, 0.09f}, tex_armadura, WHITE); //rodillera
            caja((Vector3){0, -0.15f, 0}, (Vector3){0.15f, 0.3f, 0.17f}, tex_armadura, (Color){225, 225, 230, 255}); //espinilla
            caja((Vector3){0, -0.33f, 0.04f}, (Vector3){0.17f, 0.1f, 0.27f}, tex_cuero, WHITE); //bota
        rlPopMatrix();
    rlPopMatrix();
}

//La espada en la mano: el mango, la guarda, la hoja y el pomo, todo a lo largo de +Z
static void dibujar_espada(void)
{
    caja((Vector3){0, 0, 0}, (Vector3){0.045f, 0.045f, 0.15f}, tex_cuero, WHITE); //mango
    esfera((Vector3){0, 0, -0.09f}, (Vector3){0.035f, 0.035f, 0.035f}, tex_armadura, (Color){230, 190, 80, 255}); //pomo
    caja((Vector3){0, 0, 0.09f}, (Vector3){0.24f, 0.04f, 0.04f}, tex_armadura, (Color){230, 190, 80, 255}); //guarda
    caja((Vector3){0, 0, 0.42f}, (Vector3){0.07f, 0.018f, 0.62f}, tex_armadura, (Color){255, 255, 255, 255}); //hoja
}

//Un brazo: hombrera redonda, brazo, codo y antebrazo (guante). El derecho trae la espada
static void dibujar_brazo(float lado, float angulo, float codo, int con_espada)
{
    rlPushMatrix();
        rlTranslatef(0.31f * lado, 0.46f, 0.0f); //el hombro
        rlRotatef(-angulo, 1, 0, 0);
        caja((Vector3){0, -0.14f, 0}, (Vector3){0.13f, 0.26f, 0.14f}, tex_malla, WHITE); //brazo (cota de malla)
        esfera((Vector3){0.02f * lado, 0.03f, 0}, (Vector3){0.16f, 0.11f, 0.16f}, tex_armadura, WHITE); //hombrera redonda

        rlPushMatrix();
            rlTranslatef(0.0f, -0.27f, 0.0f); //el codo
            rlRotatef(-codo, 1, 0, 0); //el antebrazo se dobla hacia adelante
            caja((Vector3){0, -0.11f, 0}, (Vector3){0.13f, 0.23f, 0.14f}, tex_cuero, WHITE); //guante

            if (con_espada)
            {
                rlPushMatrix();
                    rlTranslatef(0.0f, -0.22f, 0.0f); //la mano
                    rlRotatef(70.0f, 1, 0, 0); //inclina la hoja para que apunte hacia adelante y abajo
                    dibujar_espada();
                rlPopMatrix();
            }
        rlPopMatrix();
    rlPopMatrix();
}

//La capa cuelga de la espalda en 5 tramos. Cada tramo se dobla un poco mas que el anterior,
//y al caminar se levanta hacia atras y ondea con un seno
static void dibujar_capa(const AnimCaballero *a)
{
    const int TRAMOS = 5;
    const float LARGO = 0.19f;
    float y = 0.5f, z = -0.17f; //donde se amarra (arriba de la espalda)
    float angulo = (4.0f + 22.0f * a->caminar + sinf(a->tiempo * 5.0f) * 4.0f * a->caminar) * DEG2RAD;

    rlSetTexture(tex_capa.id);
    rlBegin(RL_TRIANGLES);
    for (int i = 0; i < TRAMOS; i++)
    {
        float ancho0 = 0.23f + 0.04f * i, ancho1 = 0.23f + 0.04f * (i + 1); //se abre hacia abajo
        float ny = y - cosf(angulo) * LARGO;
        float nz = z - sinf(angulo) * LARGO;

        //Normal del tramo (hacia atras). Se usa fabs para que la tela se ilumine por los dos lados
        Vector3 n = {0.0f, sinf(angulo), -cosf(angulo)};
        float luz = luz_de(n);
        float luz_otro_lado = luz_de((Vector3){0.0f, -n.y, -n.z});
        if (luz_otro_lado > luz) luz = luz_otro_lado;
        color_con_luz(WHITE, luz);

        float v0 = (float)i / TRAMOS, v1 = (float)(i + 1) / TRAMOS;
        rlTexCoord2f(0, v0); rlVertex3f(-ancho0, y, z);
        rlTexCoord2f(1, v0); rlVertex3f(ancho0, y, z);
        rlTexCoord2f(1, v1); rlVertex3f(ancho1, ny, nz);
        rlTexCoord2f(0, v0); rlVertex3f(-ancho0, y, z);
        rlTexCoord2f(1, v1); rlVertex3f(ancho1, ny, nz);
        rlTexCoord2f(0, v1); rlVertex3f(-ancho1, ny, nz);

        y = ny;
        z = nz;
        angulo += (3.0f + 5.0f * a->caminar + sinf(a->tiempo * 3.0f + i) * 2.0f) * DEG2RAD;
    }
    rlEnd();
    rlSetTexture(0);
}

//La cabeza: el craneo con la cofia de malla y enfrente la mascara (el mismo grafo del combate)
static void dibujar_cabeza(Rostro *mascara)
{
    rlPushMatrix();
        rlTranslatef(0.0f, 0.75f, 0.12f);
        rlScalef(0.2f, 0.2f, 0.2f); //de aqui en adelante todo va en las medidas del rostro (de -1 a 1)

        //La parte de atras de la cabeza (el rostro solo trae la cofia de enfrente porque en el retrato no se ve atras)
        esfera((Vector3){0.0f, 0.12f, -0.95f}, (Vector3){0.95f, 1.1f, 0.7f}, tex_malla, WHITE);
        rostro_dibujar_3d(mascara); //cofia de enfrente, sombra, ojos y la mascara
    rlPopMatrix();
}

void caballero_dibujar(const AnimCaballero *a, Vector3 pies, Rostro *mascara)
{
    float s = sinf(a->fase);
    float cw = a->caminar;
    float rebote = fabsf(s) * 0.05f * cw; //sube un poco en cada paso
    float respira = sinf(a->tiempo * 2.2f) * 0.012f * (1.0f - cw); //quieto, respira

    //Sombra redonda en el piso para que no parezca que flota
    DrawCylinder((Vector3){pies.x, 0.005f, pies.z}, 0.42f, 0.42f, 0.01f, 20, (Color){0, 0, 0, 70});

    //rlgl junta todo en un lote y lo dibuja despues, entonces antes de cambiar el estado de OpenGL hay que
    //dibujar lo pendiente. Quitamos el "backface culling" porque la capa se tiene que ver por los dos lados
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();

    rlPushMatrix(); //raiz: la posicion del caballero en el mundo
        rlTranslatef(pies.x, pies.y, pies.z);
        rlRotatef(a->giro, 0, 1, 0);

        rlPushMatrix(); //la cadera
            rlTranslatef(0.0f, 0.72f + rebote, 0.0f);

            //Las piernas van en contra: cuando una va adelante la otra va atras
            dibujar_pierna( 1.0f,  s * 32.0f * cw, cw * 40.0f * fmaxf(0.0f, sinf(a->fase + 1.2f)));
            dibujar_pierna(-1.0f, -s * 32.0f * cw, cw * 40.0f * fmaxf(0.0f, -sinf(a->fase + 1.2f)));

            rlPushMatrix(); //el torso (gira un poquito al caminar)
                rlRotatef(s * 6.0f * cw, 0, 1, 0);
                rlTranslatef(0.0f, respira, 0.0f);

                caja((Vector3){0, 0.04f, 0}, (Vector3){0.46f, 0.14f, 0.3f}, tex_armadura, (Color){190, 190, 200, 255}); //faldar
                caja((Vector3){0, 0.12f, 0}, (Vector3){0.5f, 0.07f, 0.32f}, tex_cuero, WHITE); //cinturon
                caja((Vector3){0, 0.34f, 0}, (Vector3){0.5f, 0.38f, 0.32f}, tex_armadura, WHITE); //peto
                caja((Vector3){0, 0.25f, 0.165f}, (Vector3){0.18f, 0.3f, 0.01f}, tex_capa, WHITE); //franja roja del pecho
                caja((Vector3){0, 0.57f, 0}, (Vector3){0.16f, 0.1f, 0.16f}, tex_malla, WHITE); //cuello

                dibujar_capa(a);
                dibujar_cabeza(mascara);

                //Los brazos van al reves que las piernas. El derecho (con la espada) se mueve menos
                dibujar_brazo( 1.0f, -s * 28.0f * cw, 15.0f, 0); //izquierdo
                dibujar_brazo(-1.0f,  s * 12.0f * cw, 45.0f, 1); //derecho, con la espada
            rlPopMatrix();
        rlPopMatrix();
    rlPopMatrix();

    rlDrawRenderBatchActive();
    rlEnableBackfaceCulling();
}
