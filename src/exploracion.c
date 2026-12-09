/*
    El mapa: texturas, niveles, el heroe caminando, objetos (pociones, palanca, reja), el castillo en 3D y el HUD
*/
#include "juego.h"

//Camara isometrica que sigue al heroe
static Camera3D camara;
//Direcciones de la camara isometrica sobre el piso
static const Vector3 ADELANTE = {-0.7071f, 0.0f, -0.7071f};
static const Vector3 DERECHA  = {0.7071f, 0.0f, -0.7071f};

//Lo que cambia dentro de un nivel
static int pocion_tomada[MAX_POCIONES]; //1 = ya se la tomo en este intento
static int palanca_jalada = 0;
static float angulo_sol = 0.0f; //para el sol que gira en el patio
static Vector3 arboles_fondo[NUM_ARBOLES_FONDO]; //afuera del area de juego (solo se ven)
static int num_arboles_fondo = 0;

//Aviso en pantalla ("Se abrio la reja", "+1 corazon", etc.)
static const char *aviso_texto = NULL;
static float aviso_tiempo = 0.0f;

//El enemigo del nivel actual (se llena con los datos del .txt)
static Enemigo enemigo_nivel;


//Texturas del mapa (procedurales)
#define TEX_MAPA 64

static Texture2D tex_piedra;
static Texture2D tex_madera;
static Texture2D tex_pasto;
static Texture2D tex_losa;
static Texture2D tex_hojas;
static Texture2D tex_estandarte;
static Texture2D tex_alfombra;

//Ladrillos con mezcla oscura, cada fila corrida medio ladrillo
static Color pixel_piedra(int i, int j)
{
    int fila = i / 16;
    int x = (j + (fila % 2) * 16) % 32;
    if (i % 16 < 2 || x < 2) return (Color){60, 58, 55, 255};
    float k = 0.8f + 0.25f * ruido(i, j) + 0.15f * ruido(fila, (j + (fila % 2) * 16) / 32);
    return multiplicar_color((Color){150, 145, 135, 255}, k);
}

//Tablas de madera con vetas
static Color pixel_madera(int i, int j)
{
    if (j % 16 == 0) return (Color){60, 38, 20, 255};
    float veta = 0.85f + 0.15f * sinf(i * 0.4f + sinf(j * 0.7f) * 2.0f);
    return multiplicar_color((Color){150, 100, 55, 255}, veta * (0.9f + 0.15f * ruido(i, j)));
}

//Pasto con puntitos claros
static Color pixel_pasto(int i, int j)
{
    float r = ruido(i, j);
    float k = 0.85f + 0.2f * r;
    if (r > 0.93f) k = 1.3f;
    return multiplicar_color((Color){75, 125, 60, 255}, k);
}

//Losas de piedra del piso: cuadros grandes de 32 pixeles, cada uno con su tono
static Color pixel_losa(int i, int j)
{
    if (i % 32 < 2 || j % 32 < 2) return (Color){45, 43, 42, 255}; //la junta entre losas
    float k = 0.8f + 0.2f * ruido(i / 32, j / 32) + 0.12f * ruido(i, j);
    return multiplicar_color((Color){120, 118, 112, 255}, k);
}

//Hojas: verde con manchas claras y oscuras
static Color pixel_hojas(int i, int j)
{
    float k = 0.7f + 0.3f * ruido(i / 4, j / 4) + 0.15f * ruido(i, j);
    return multiplicar_color((Color){60, 120, 50, 255}, k);
}

//Estandarte: rojo con orilla dorada y un circulo dorado en medio
static Color pixel_estandarte(int i, int j)
{
    if (i < 4 || i > 59 || j < 4 || j > 59) return (Color){210, 170, 60, 255};
    float dx = j - 31.5f, dy = i - 28.0f;
    float d = sqrtf(dx * dx + dy * dy);
    if (d < 13.0f && d > 9.0f) return (Color){210, 170, 60, 255};
    if (d <= 9.0f) return (Color){110, 50, 150, 255}; //morado como la mascara
    return multiplicar_color((Color){150, 25, 30, 255}, 0.9f + 0.15f * ruido(i, j));
}

//Alfombra: roja con rombos dorados muy tenues
static Color pixel_alfombra(int i, int j)
{
    int x = abs(j - 32), y = abs(i - 32);
    float k = 0.9f + 0.1f * ruido(i, j);
    if (x + y == 20 || x + y == 21) return (Color){170, 120, 50, 255};
    return multiplicar_color((Color){130, 20, 28, 255}, k);
}

void cargar_texturas_mapa(void)
{
    tex_piedra = generar_textura(TEX_MAPA, pixel_piedra);
    tex_madera = generar_textura(TEX_MAPA, pixel_madera);
    tex_pasto = generar_textura(TEX_MAPA, pixel_pasto);
    tex_losa = generar_textura(TEX_MAPA, pixel_losa);
    tex_hojas = generar_textura(TEX_MAPA, pixel_hojas);
    tex_estandarte = generar_textura(TEX_MAPA, pixel_estandarte);
    tex_alfombra = generar_textura(TEX_MAPA, pixel_alfombra);
}

void descargar_texturas_mapa(void)
{
    UnloadTexture(tex_piedra);
    UnloadTexture(tex_madera);
    UnloadTexture(tex_pasto);
    UnloadTexture(tex_losa);
    UnloadTexture(tex_hojas);
    UnloadTexture(tex_estandarte);
    UnloadTexture(tex_alfombra);
}


//Colisiones
//Caja AABB a partir del centro y el tamaño
BoundingBox caja_de(Vector3 centro, Vector3 tam)
{
    BoundingBox caja;
    caja.min = (Vector3){centro.x - tam.x/2, centro.y - tam.y/2, centro.z - tam.z/2};
    caja.max = (Vector3){centro.x + tam.x/2, centro.y + tam.y/2, centro.z + tam.z/2};
    return caja;
}

//1 si el heroe en pos choca con alguna pared
int choca_con_paredes(Vector3 pos, float tam)
{
    BoundingBox caja_heroe = caja_de(pos, (Vector3){tam, tam, tam});

    for (int i = 0; i < nivel_actual->num_paredes; i++)
    {
        const Pared *p = &nivel_actual->paredes[i];
        if (!p->activa) continue; //la reja abierta ya no estorba
        BoundingBox caja_pared = caja_de(p->centro, p->tam);
        if (CheckCollisionBoxes(caja_heroe, caja_pared))
        {
            return 1;
        }
    }
    return 0;
}


//Estado: EXPLORACION
//Muestra un aviso arriba de la pantalla por unos segundos
void avisar(const char *texto)
{
    aviso_texto = texto;
    aviso_tiempo = DURACION_AVISO;
}

//Entra al nivel n: el heroe en su inicio, el enemigo con los datos del .txt, pociones, reja y antorcha
void entrar_nivel(Nivel *n)
{
    nivel_actual = n;
    tiempo_nivel = 0.0f;
    heroe.pos = n->pos_heroe;
    caballero_reiniciar(&heroe.anim);

    enemigo_nivel.nombre = n->enemigo;
    enemigo_nivel.pos = n->pos_enemigo;
    enemigo_nivel.tam = n->tam_enemigo;
    enemigo_nivel.color = n->color_enemigo;
    enemigo_nivel.vivo = 1;
    enemigo_nivel.partitura = partitura_de(n->cancion);
    enemigo_nivel.es_tutorial = n->es_tutorial;
    enemigo_nivel.es_brujo = n->es_brujo;
    enemigo_nivel.tipo_ataque = n->ataque;

    for (int i = 0; i < MAX_POCIONES; i++) pocion_tomada[i] = 0;
    palanca_jalada = 0;
    for (int i = 0; i < n->num_paredes; i++)
    {
        TipoPared t = n->paredes[i].tipo;
        if (t == PARED_REJA || t == PARED_PUERTA) n->paredes[i].activa = 1; //reja y puerta vuelven a estar cerradas
    }

    //Luz: afuera sol fuerte, adentro poca luz y las antorchas de los muros
    luz_poner_ambiente(n->interior ? LUZ_AMBIENTE_INTERIOR : LUZ_AMBIENTE);
    luz_poner_sol(n->sol, SOL_COLOR, n->interior ? SOL_INTENSIDAD_INTERIOR : SOL_INTENSIDAD);
    luz_quitar_antorchas();
    for (int i = 0; i < n->num_antorchas; i++)
    {
        EnMuro a = n->antorchas[i];
        Vector3 p = {a.pos.x + a.dir.x * 0.3f, a.pos.y + 0.1f, a.pos.z + a.dir.z * 0.3f}; //la luz un poco hacia el cuarto
        luz_agregar_antorcha(p, ANTORCHA_COLOR, ANTORCHA_INTENSIDAD, ANTORCHA_ALCANCE);
    }

    //Afuera: arboles de adorno alrededor del area de juego, en lugares "al azar" (siempre los mismos por el ruido)
    num_arboles_fondo = 0;
    for (int k = 0; !n->interior && k < 400 && num_arboles_fondo < NUM_ARBOLES_FONDO; k++)
    {
        float x = (ruido(k, 11) - 0.5f) * (n->ancho + 2 * MARGEN_FONDO - 4);
        float z = (ruido(k, 23) - 0.5f) * (n->largo + 2 * MARGEN_FONDO - 4);
        int fuera = fabsf(x) > n->ancho / 2.0f + 1.5f || z > n->largo / 2.0f + 1.0f; //no adentro del castillo
        if (fuera) arboles_fondo[num_arboles_fondo++] = (Vector3){x, 0.0f, z};
    }

    camara.target = (Vector3){heroe.pos.x, 0.0f, heroe.pos.z};
    camara.position = (Vector3){camara.target.x + DISTANCIA_CAMARA.x, DISTANCIA_CAMARA.y, camara.target.z + DISTANCIA_CAMARA.z};
    aviso_tiempo = 0.0f;
}

//Partida nueva: vida llena y desde el primer nivel
void reiniciar_mundo(void)
{
    heroe.tam = 0.7f;
    heroe.velocidad = 5.0f;
    heroe.vida_medios = VIDA_MAX_MEDIOS;
    tutorial_visto = 0;
    juego_terminado = 0;
    tiempo_partida = 0.0f;
    partida_iniciar(nombre_jugador);

    camara.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camara.fovy = 14.0f;
    camara.projection = CAMERA_ORTHOGRAPHIC;

    if (primer_nivel != NULL) entrar_nivel(primer_nivel);
}

//1 si el heroe toca un objeto en p (solo cuenta x y z, como si fuera un circulo en el piso)
int toca(Vector3 p, float radio)
{
    float dx = heroe.pos.x - p.x, dz = heroe.pos.z - p.z;
    float r = radio + heroe.tam / 2;
    return dx * dx + dz * dz < r * r;
}

//Pociones, palanca y salida. Regresa 1 si el heroe cambio de nivel o termino el juego
int revisar_objetos(void)
{
    for (int i = 0; i < nivel_actual->num_pociones; i++)
    {
        if (!pocion_tomada[i] && toca(nivel_actual->pociones[i], 0.3f) && heroe.vida_medios < VIDA_MAX_MEDIOS)
        {
            pocion_tomada[i] = 1;
            heroe.vida_medios += CURA_POCION;
            if (heroe.vida_medios > VIDA_MAX_MEDIOS) heroe.vida_medios = VIDA_MAX_MEDIOS;
            avisar("+1 corazon");
        }
    }

    if (nivel_actual->tiene_palanca && !palanca_jalada && toca(nivel_actual->pos_palanca, 0.3f))
    {
        palanca_jalada = 1;
        for (int i = 0; i < nivel_actual->num_paredes; i++)
        {
            if (nivel_actual->paredes[i].tipo == PARED_REJA) nivel_actual->paredes[i].activa = 0;
        }
        avisar("Se abrio la reja");
    }

    //Al vencer al enemigo se abre la puerta
    if (!enemigo_nivel.vivo)
    {
        for (int i = 0; i < nivel_actual->num_paredes; i++)
        {
            if (nivel_actual->paredes[i].tipo == PARED_PUERTA) nivel_actual->paredes[i].activa = 0;
        }
    }

    if (nivel_actual->tiene_salida && toca(nivel_actual->pos_salida, 0.6f))
    {
        if (enemigo_nivel.vivo)
        {
            if (aviso_tiempo <= 0.0f) avisar("La salida se abre al vencer al enemigo");
        }
        else if (nivel_actual->siguiente != NULL)
        {
            entrar_nivel(nivel_actual->siguiente); //avanzar en la lista ligada
            return 1;
        }
        else
        {
            juego_terminado = 1; //era el ultimo nivel
            pila_vaciar(&pila);
            pila_push(&pila, ESTADO_MENU);
            return 1;
        }
    }
    return 0;
}

//Movimiento del heroe, colisiones y camara
void actualizar_exploracion(float dt)
{
    //Teclas de prueba: K quita y L da medio corazon
    if (IsKeyPressed(KEY_K))
    {
        heroe.vida_medios--;
    }
    if (IsKeyPressed(KEY_L) && heroe.vida_medios < VIDA_MAX_MEDIOS)
    {
        heroe.vida_medios++;
    }

    if (heroe.vida_medios <= 0)
    {
        pila_vaciar(&pila);
        pila_push(&pila, ESTADO_MENU);
        mostrar_resultado(0, 0);
        return;
    }

    //El cronometro solo avanza jugando (en pausa, tutorial y resultado no se llama esta funcion)
    tiempo_partida += dt;
    tiempo_nivel += dt;

    if (IsKeyPressed(KEY_P))
    {
        pila_push(&pila, ESTADO_PAUSA);
        return;
    }

    //Teclado a direccion del mundo (la camara esta en diagonal)
    float en_x = 0.0f;
    float en_y = 0.0f;
    if (IsKeyDown(KEY_D)) en_x += 1.0f;
    if (IsKeyDown(KEY_A)) en_x -= 1.0f;
    if (IsKeyDown(KEY_W)) en_y += 1.0f;
    if (IsKeyDown(KEY_S)) en_y -= 1.0f;

    float mov_x = DERECHA.x * en_x + ADELANTE.x * en_y;
    float mov_z = DERECHA.z * en_x + ADELANTE.z * en_y;

    float largo = sqrtf(mov_x * mov_x + mov_z * mov_z);
    if (largo > 0.0f)
    {
        mov_x /= largo;
        mov_z /= largo;
    }

    //Las antorchas parpadean y el sol del patio gira
    luz_parpadear_antorchas((float)GetTime());

    //El sol del patio da vueltas en circulo (x = coseno, z = seno) a la misma altura
    if (nivel_actual->sol_gira)
    {
        angulo_sol += SOL_VELOCIDAD * dt;
        luz_poner_sol((Vector3){cosf(angulo_sol), SOL_ALTURA, sinf(angulo_sol)}, SOL_COLOR, SOL_INTENSIDAD);
    }

    if (aviso_tiempo > 0.0f) aviso_tiempo -= dt;

    //Animacion del caballero y mascara seria en el mapa
    caballero_animar(&heroe.anim, mov_x, mov_z, dt);

    if (mascara_heroe.expresion != EXPRESION_SERIA) rostro_poner_expresion(&mascara_heroe, EXPRESION_SERIA);
    rostro_actualizar(&mascara_heroe, dt);

    //Un eje a la vez para poder deslizarse por las paredes
    Vector3 nueva = heroe.pos;

    nueva.x += mov_x * heroe.velocidad * dt;
    if (choca_con_paredes(nueva, heroe.tam))
    {
        nueva.x = heroe.pos.x;
    }

    nueva.z += mov_z * heroe.velocidad * dt;
    if (choca_con_paredes(nueva, heroe.tam))
    {
        nueva.z = heroe.pos.z;
    }

    heroe.pos = nueva;

    //No salir del mapa
    float limite_x = nivel_actual->ancho / 2.0f - heroe.tam / 2;
    float limite_z = nivel_actual->largo / 2.0f - heroe.tam / 2;
    if (heroe.pos.x >  limite_x) heroe.pos.x =  limite_x;
    if (heroe.pos.x < -limite_x) heroe.pos.x = -limite_x;
    if (heroe.pos.z >  limite_z) heroe.pos.z =  limite_z;
    if (heroe.pos.z < -limite_z) heroe.pos.z = -limite_z;

    //Pociones, palanca y salida (si cambia de nivel ya no sigue este frame)
    if (revisar_objetos()) return;

    //Tocar al enemigo empieza el combate (o el tutorial)
    if (enemigo_nivel.vivo)
    {
        BoundingBox caja_heroe = caja_de(heroe.pos, (Vector3){heroe.tam, heroe.tam, heroe.tam});
        BoundingBox caja_enemigo = caja_de(enemigo_nivel.pos, (Vector3){enemigo_nivel.tam, enemigo_nivel.tam, enemigo_nivel.tam});
        if (CheckCollisionBoxes(caja_heroe, caja_enemigo))
        {
            if (enemigo_nivel.es_tutorial && !tutorial_visto)
            {
                iniciar_tutorial(&enemigo_nivel);
            }
            else
            {
                iniciar_combate(&enemigo_nivel);
            }
            return;
        }
    }

    //La camara sigue al heroe con retraso (lerp)
    float t = 5.0f * dt;
    if (t > 1.0f) t = 1.0f;
    camara.target.x += (heroe.pos.x - camara.target.x) * t;
    camara.target.z += (heroe.pos.z - camara.target.z) * t;
    camara.position.x = camara.target.x + DISTANCIA_CAMARA.x;
    camara.position.y = camara.target.y + DISTANCIA_CAMARA.y;
    camara.position.z = camara.target.z + DISTANCIA_CAMARA.z;
}


//Antorcha en el muro: soporte de fierro y la flama (la flama no usa luz porque ella es la luz)
void dibujar_antorcha(const EnMuro *a)
{
    Color fierro = {60, 60, 66, 255};
    rlPushMatrix();
        rlTranslatef(a->pos.x, a->pos.y, a->pos.z);
        rlRotatef(atan2f(a->dir.x, a->dir.z) * RAD2DEG, 0, 1, 0); //+z local apunta hacia el cuarto
        luz_caja((Vector3){0, -0.12f, -0.06f}, (Vector3){0.06f, 0.06f, 0.14f}, (Texture2D){0}, fierro, MAT_ACERO);
        luz_caja((Vector3){0, -0.18f, 0}, (Vector3){0.05f, 0.18f, 0.05f}, (Texture2D){0}, fierro, MAT_ACERO);
        luz_caja((Vector3){0, -0.04f, 0}, (Vector3){0.14f, 0.08f, 0.14f}, (Texture2D){0}, fierro, MAT_ACERO);
    rlPopMatrix();

    float t = (float)GetTime();
    float tam = 1.0f + 0.12f * sinf(t * 11.0f + a->pos.x);
    DrawSphere((Vector3){a->pos.x, a->pos.y + 0.05f, a->pos.z}, 0.12f * tam, (Color){255, 120, 30, 255});
    DrawSphere((Vector3){a->pos.x, a->pos.y + 0.11f, a->pos.z}, 0.07f * tam, (Color){255, 220, 90, 255});
}
//Reja de barrotes de fierro (solo se dibuja si esta cerrada)
void dibujar_reja(const Pared *p)
{
    if (!p->activa) return;
    Color fierro = {90, 90, 100, 255};
    for (int i = 0; i < 5; i++)
    {
        float x = p->centro.x - p->tam.x / 2 + p->tam.x * (i + 0.5f) / 5;
        luz_caja((Vector3){x, p->centro.y, p->centro.z}, (Vector3){0.08f, p->tam.y, 0.08f}, (Texture2D){0}, fierro, MAT_ACERO);
    }
    luz_caja((Vector3){p->centro.x, p->centro.y + p->tam.y / 2 - 0.1f, p->centro.z}, (Vector3){p->tam.x, 0.08f, 0.1f}, (Texture2D){0}, fierro, MAT_ACERO);
    luz_caja((Vector3){p->centro.x, p->centro.y - p->tam.y / 4, p->centro.z}, (Vector3){p->tam.x, 0.08f, 0.1f}, (Texture2D){0}, fierro, MAT_ACERO);
}

//Pocion roja que flota y sube y baja
void dibujar_pocion(Vector3 p)
{
    float y = 0.35f + 0.06f * sinf((float)GetTime() * 3.0f + p.x);
    luz_esfera((Vector3){p.x, y, p.z}, (Vector3){0.17f, 0.17f, 0.17f}, (Texture2D){0}, (Color){200, 30, 60, 255}, MAT_MASCARA);
    luz_caja((Vector3){p.x, y + 0.2f, p.z}, (Vector3){0.07f, 0.12f, 0.07f}, (Texture2D){0}, (Color){200, 210, 220, 255}, MAT_ACERO);
    luz_caja((Vector3){p.x, y + 0.29f, p.z}, (Vector3){0.09f, 0.06f, 0.09f}, tex_madera, WHITE, MAT_CUERO);
}

//Palanca: la base y el palo, que se inclina al otro lado cuando ya se jalo
void dibujar_palanca(Vector3 p)
{
    luz_caja((Vector3){p.x, 0.08f, p.z}, (Vector3){0.45f, 0.16f, 0.3f}, tex_piedra, WHITE, MAT_PIEDRA);
    rlPushMatrix();
        rlTranslatef(p.x, 0.16f, p.z);
        rlRotatef(palanca_jalada ? -35.0f : 35.0f, 0, 0, 1);
        luz_caja((Vector3){0, 0.25f, 0}, (Vector3){0.06f, 0.5f, 0.06f}, tex_madera, WHITE, MAT_CUERO);
        luz_esfera((Vector3){0, 0.52f, 0}, (Vector3){0.07f, 0.07f, 0.07f}, (Texture2D){0}, (Color){200, 40, 40, 255}, MAT_MASCARA);
    rlPopMatrix();
}

//Puerta de madera: cerrada tapa la celda, abierta se ve girada hacia el cuarto y atras un hueco oscuro
void dibujar_puerta(const Pared *p, Vector3 dir)
{
    rlPushMatrix();
        rlTranslatef(p->centro.x, 0.0f, p->centro.z);
        rlRotatef(atan2f(dir.x, dir.z) * RAD2DEG, 0, 1, 0); //+z local apunta hacia el piso libre
        if (p->activa)
        {
            luz_caja((Vector3){0, p->tam.y / 2, 0}, (Vector3){1.0f, p->tam.y, 0.25f}, tex_madera, WHITE, MAT_CUERO);
            luz_caja((Vector3){0, 0.5f, 0.14f}, (Vector3){1.0f, 0.08f, 0.03f}, (Texture2D){0}, (Color){60, 60, 66, 255}, MAT_ACERO);
            luz_caja((Vector3){0, 1.6f, 0.14f}, (Vector3){1.0f, 0.08f, 0.03f}, (Texture2D){0}, (Color){60, 60, 66, 255}, MAT_ACERO);
        }
        else
        {
            luz_caja((Vector3){0, p->tam.y / 2, -0.3f}, (Vector3){0.95f, p->tam.y, 0.1f}, (Texture2D){0}, (Color){15, 12, 12, 255}, MAT_TELA);
            luz_caja((Vector3){-0.45f, p->tam.y / 2, 0.5f}, (Vector3){0.1f, p->tam.y, 1.0f}, tex_madera, WHITE, MAT_CUERO);
        }
    rlPopMatrix();
}

//Escalera: 5 escalones que suben hacia el muro (al lado contrario del piso libre)
void dibujar_escalera(Vector3 pos, Vector3 dir)
{
    rlPushMatrix();
        rlTranslatef(pos.x, 0.0f, pos.z);
        rlRotatef(atan2f(dir.x, dir.z) * RAD2DEG, 0, 1, 0);
        for (int k = 0; k < 5; k++)
        {
            float alto = 0.2f * (k + 1);
            luz_caja((Vector3){0, alto / 2, 0.4f - k * 0.2f}, (Vector3){0.95f, alto, 0.2f}, tex_piedra, WHITE, MAT_PIEDRA);
        }
    rlPopMatrix();
}

//Maceta de piedra con un arbusto
void dibujar_maceta(Vector3 p)
{
    luz_cilindro((Vector3){p.x, 0.0f, p.z}, 0.28f, 0.36f, 0.45f, tex_losa, WHITE, MAT_PIEDRA);
    luz_cilindro((Vector3){p.x, 0.45f, p.z}, 0.4f, 0.4f, 0.08f, tex_losa, WHITE, MAT_PIEDRA); //la orilla
    luz_esfera((Vector3){p.x, 0.72f, p.z}, (Vector3){0.36f, 0.3f, 0.36f}, tex_hojas, WHITE, MAT_TELA);
}
//Arbol: tronco y tres esferas de hojas
void dibujar_arbol(Vector3 p)
{
    luz_cilindro((Vector3){p.x, 0.0f, p.z}, 0.15f, 0.1f, 1.2f, tex_madera, (Color){150, 120, 100, 255}, MAT_CUERO);
    luz_esfera((Vector3){p.x, 1.45f, p.z}, (Vector3){0.65f, 0.5f, 0.65f}, tex_hojas, WHITE, MAT_TELA);
    luz_esfera((Vector3){p.x + 0.15f, 1.9f, p.z - 0.1f}, (Vector3){0.45f, 0.4f, 0.45f}, tex_hojas, WHITE, MAT_TELA);
    luz_esfera((Vector3){p.x - 0.25f, 1.65f, p.z + 0.2f}, (Vector3){0.35f, 0.3f, 0.35f}, tex_hojas, WHITE, MAT_TELA);
}

//Columna: base, el cuerpo redondo y el capitel
void dibujar_columna(const Pared *p)
{
    float alto = p->tam.y;
    luz_caja((Vector3){p->centro.x, 0.08f, p->centro.z}, (Vector3){0.8f, 0.16f, 0.8f}, tex_losa, WHITE, MAT_PIEDRA);
    luz_cilindro((Vector3){p->centro.x, 0.16f, p->centro.z}, 0.28f, 0.26f, alto - 0.32f, tex_losa, WHITE, MAT_PIEDRA);
    luz_caja((Vector3){p->centro.x, alto - 0.08f, p->centro.z}, (Vector3){0.8f, 0.16f, 0.8f}, tex_losa, WHITE, MAT_PIEDRA);
}

//Torre de esquina: cuadrada, mas ancha y alta que los muros, con almenas en los 4 lados
void dibujar_torre(Vector3 centro, float alto)
{
    float lado = 1.8f;
    luz_caja((Vector3){centro.x, alto / 2, centro.z}, (Vector3){lado, alto, lado}, tex_piedra, WHITE, MAT_PIEDRA);
    for (int k = 0; k < 3; k++)
    {
        float d = -lado / 2 + 0.25f + k * (lado - 0.5f) / 2; //3 almenas por lado
        luz_caja((Vector3){centro.x + d, alto + 0.22f, centro.z - lado / 2 + 0.2f}, (Vector3){0.5f, 0.45f, 0.4f}, tex_piedra, WHITE, MAT_PIEDRA);
        luz_caja((Vector3){centro.x + d, alto + 0.22f, centro.z + lado / 2 - 0.2f}, (Vector3){0.5f, 0.45f, 0.4f}, tex_piedra, WHITE, MAT_PIEDRA);
        luz_caja((Vector3){centro.x - lado / 2 + 0.2f, alto + 0.22f, centro.z + d}, (Vector3){0.4f, 0.45f, 0.5f}, tex_piedra, WHITE, MAT_PIEDRA);
        luz_caja((Vector3){centro.x + lado / 2 - 0.2f, alto + 0.22f, centro.z + d}, (Vector3){0.4f, 0.45f, 0.5f}, tex_piedra, WHITE, MAT_PIEDRA);
    }
}
//Almenas: los cuadros de arriba de un muro alto (uno si y uno no), a lo largo de su lado mas largo
void dibujar_almenas(Vector3 centro, Vector3 tam)
{
    float arriba = centro.y + tam.y / 2;
    int en_x = tam.x >= tam.z;
    float largo = en_x ? tam.x : tam.z;
    float inicio = en_x ? centro.x - tam.x / 2 : centro.z - tam.z / 2;
    for (float d = inicio; d + 0.5f <= inicio + largo + 0.01f; d += 1.0f)
    {
        if (en_x) luz_caja((Vector3){d + 0.25f, arriba + 0.22f, centro.z}, (Vector3){0.5f, 0.45f, tam.z}, tex_piedra, WHITE, MAT_PIEDRA);
        else luz_caja((Vector3){centro.x, arriba + 0.22f, d + 0.25f}, (Vector3){tam.x, 0.45f, 0.5f}, tex_piedra, WHITE, MAT_PIEDRA);
    }
}
//Estandarte colgado del muro; se mece poquito
void dibujar_estandarte(const EnMuro *e)
{
    float meneo = sinf((float)GetTime() * 1.5f + e->pos.x) * 3.0f;
    rlPushMatrix();
        rlTranslatef(e->pos.x, e->pos.y, e->pos.z);
        rlRotatef(atan2f(e->dir.x, e->dir.z) * RAD2DEG, 0, 1, 0);
        luz_caja((Vector3){0, 0, 0}, (Vector3){0.8f, 0.05f, 0.05f}, (Texture2D){0}, (Color){60, 60, 66, 255}, MAT_ACERO); //el palo
        rlRotatef(meneo, 1, 0, 0);
        luz_caja((Vector3){0, -0.7f, 0.02f}, (Vector3){0.65f, 1.3f, 0.03f}, tex_estandarte, WHITE, MAT_TELA);
    rlPopMatrix();
}

//El castillo detras de la fachada: un bloque de piedra con muros a los lados y torres atras,
//para que del otro lado de la puerta no se vea pasto
void dibujar_castillo(const Nivel *n)
{
    float fondo = PROFUNDIDAD_CASTILLO;
    float frente = -n->largo / 2.0f; //la orilla de atras de la fila de la fachada
    float izq = -n->ancho / 2.0f, der = n->ancho / 2.0f;
    float zc = frente - fondo / 2;

    //El cuerpo del castillo y su techo de losas (un poco abajo de la fachada para que asomen las almenas)
    luz_caja_baldosa((Vector3){0, ALTO_CASTILLO / 2, zc}, (Vector3){(float)n->ancho, ALTO_CASTILLO, fondo}, tex_piedra, WHITE, MAT_PIEDRA, 2.0f);
    luz_caja_baldosa((Vector3){0, ALTO_CASTILLO + 0.05f, zc}, (Vector3){n->ancho - 2.0f, 0.1f, fondo - 2.0f}, tex_losa, WHITE, MAT_PIEDRA, 2.0f);

    //Muros de los lados y de atras, a la altura de la fachada, con almenas
    Vector3 muros[3][2] = {
        {{izq + 0.5f, 2.0f, zc}, {1.0f, 4.0f, fondo}},
        {{der - 0.5f, 2.0f, zc}, {1.0f, 4.0f, fondo}},
        {{0.0f, 2.0f, frente - fondo + 0.5f}, {(float)n->ancho, 4.0f, 1.0f}}
    };
    for (int i = 0; i < 3; i++)
    {
        luz_caja_baldosa(muros[i][0], muros[i][1], tex_piedra, WHITE, MAT_PIEDRA, 1.0f);
        dibujar_almenas(muros[i][0], muros[i][1]);
    }

    //Torres en las esquinas de atras
    dibujar_torre((Vector3){izq + 0.5f, 0, frente - fondo + 0.5f}, 5.5f);
    dibujar_torre((Vector3){der - 0.5f, 0, frente - fondo + 0.5f}, 5.5f);
}

//El fondo detras del nivel: cielo y pasto alrededor afuera; adentro el resto del castillo (muros a la altura de arriba)
void dibujar_fondo_3d(const Nivel *n)
{
    float ancho = n->ancho + 2 * MARGEN_FONDO, largo = n->largo + 2 * MARGEN_FONDO;
    if (n->interior) ancho = n->ancho + 2 * MARGEN_FONDO_INTERIOR;
    if (!n->interior)
    {
        luz_caja_baldosa((Vector3){0.0f, -0.05f, 0.0f}, (Vector3){ancho, 0.1f, largo}, tex_pasto, WHITE, MAT_PASTO, 2.0f);
        for (int i = 0; i < num_arboles_fondo; i++) dibujar_arbol(arboles_fondo[i]);
        if (n->tiene_castillo) dibujar_castillo(n);
        return;
    }

    //Adentro: 4 bloques de muro alrededor del nivel, como si el castillo siguiera
    Color oscuro = {120, 115, 110, 255};
    float m = MARGEN_FONDO_INTERIOR, a = 1.5f;
    luz_caja_baldosa((Vector3){0, a / 2, -n->largo / 2.0f - m / 2}, (Vector3){ancho, a, m}, tex_piedra, oscuro, MAT_PIEDRA, 2.0f);
    luz_caja_baldosa((Vector3){0, a / 2,  n->largo / 2.0f + m / 2}, (Vector3){ancho, a, m}, tex_piedra, oscuro, MAT_PIEDRA, 2.0f);
    luz_caja_baldosa((Vector3){-n->ancho / 2.0f - m / 2, a / 2, 0}, (Vector3){m, a, (float)n->largo}, tex_piedra, oscuro, MAT_PIEDRA, 2.0f);
    luz_caja_baldosa((Vector3){ n->ancho / 2.0f + m / 2, a / 2, 0}, (Vector3){m, a, (float)n->largo}, tex_piedra, oscuro, MAT_PIEDRA, 2.0f);
}


//HUD
//Corazon con dos circulos y un triangulo
void dibujar_corazon(float x, float y, float tam, Color color)
{
    float r = tam / 4.0f;

    DrawCircle((int)(x + r), (int)(y + r), r, color);
    DrawCircle((int)(x + 3 * r), (int)(y + r), r, color);

    DrawTriangle((Vector2){x, y + r * 1.3f}, (Vector2){x + tam / 2, y + tam}, (Vector2){x + tam, y + r * 1.3f}, color);
}

//Un corazon lleno, a la mitad o vacio
void dibujar_corazon_vida(float x, float y, float tam, int medios_de_este)
{
    const Color ROJO = {220, 40, 50, 255};
    const Color VACIO = {70, 70, 80, 255};

    dibujar_corazon(x, y, tam, VACIO);

    if (medios_de_este >= 2)
    {
        dibujar_corazon(x, y, tam, ROJO);
    }
    else if (medios_de_este == 1)
    {
        BeginScissorMode((int)x, (int)y, (int)(tam / 2), (int)tam);
            dibujar_corazon(x, y, tam, ROJO);
        EndScissorMode();
    }
}

//Los 5 corazones
void dibujar_vidas(float x0, float y0, int medios)
{
    const float tam = 36.0f;

    for (int i = 0; i < VIDA_MAX_MEDIOS / 2; i++)
    {
        float x = x0 + i * (tam + 8);
        dibujar_corazon_vida(x, y0, tam, medios - i * 2);
    }
}

//Los corazones con la vida del heroe
void dibujar_hud(float x0, float y0)
{
    dibujar_vidas(x0, y0, heroe.vida_medios);
}

//Nombre del jugador y el cronometro (mm:ss) arriba a la derecha
void dibujar_cronometro(void)
{
    int minutos = (int)tiempo_partida / 60;
    int segundos = (int)tiempo_partida % 60;
    const char *texto = TextFormat("%s%s   %02d:%02d", nombre_jugador, cuenta_activa() ? "" : " (invitado)", minutos, segundos);
    texto_dibujar(texto, ANCHO_VENTANA - texto_medir(texto, 20) - 110, 12, 20, RAYWHITE); //a la izquierda de los FPS
}

//Dibuja el mapa: piso, paredes, objetos, heroe y enemigo
void dibujar_exploracion(void)
{
    Nivel *n = nivel_actual;

    //Cielo afuera, oscuridad morada adentro (degradado de arriba hacia abajo)
    if (n->interior) DrawRectangleGradientV(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){28, 22, 38, 255}, (Color){8, 6, 12, 255});
    else DrawRectangleGradientV(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){120, 175, 230, 255}, (Color){215, 230, 240, 255});

    BeginMode3D(camara);

        dibujar_fondo_3d(n);

        //El piso segun el nivel: pasto afuera, losas o madera adentro
        Vector3 tam_piso = {(float)n->ancho, 0.1f, (float)n->largo};
        if (n->piso == PISO_PIEDRA) luz_caja((Vector3){0.0f, -0.05f, 0.0f}, tam_piso, tex_losa, WHITE, MAT_PIEDRA);
        else if (n->piso == PISO_MADERA) luz_caja((Vector3){0.0f, -0.05f, 0.0f}, tam_piso, tex_madera, (Color){200, 185, 170, 255}, MAT_CUERO);
        else if (n->interior) luz_caja((Vector3){0.0f, -0.05f, 0.0f}, tam_piso, tex_pasto, WHITE, MAT_PASTO); //afuera el pasto ya lo puso el fondo

        for (int i = 0; i < n->num_alfombra; i++)
        {
            Vector3 c = n->alfombra[i];
            luz_caja((Vector3){c.x, 0.01f, c.z}, (Vector3){1.0f, 0.02f, 1.0f}, tex_alfombra, WHITE, MAT_TELA);
        }

        for (int i = 0; i < n->num_paredes; i++)
        {
            const Pared *p = &n->paredes[i];
            if (p->tipo == PARED_REJA) dibujar_reja(p);
            else if (p->tipo == PARED_PUERTA) dibujar_puerta(p, n->dir_salida);
            else if (p->tipo == PARED_MACETA) dibujar_maceta(p->centro);
            else if (p->tipo == PARED_ARBOL) dibujar_arbol((Vector3){p->centro.x, 0.0f, p->centro.z});
            else if (p->tipo == PARED_COLUMNA) dibujar_columna(p);
            else if (p->tipo == PARED_TORRE) dibujar_torre(p->centro, p->tam.y);
            else if (p->tipo == PARED_MADERA) luz_caja(p->centro, p->tam, tex_madera, p->color, MAT_CUERO);
            else
            {
                luz_caja(p->centro, p->tam, tex_piedra, p->color, MAT_PIEDRA);
                if (p->centro.y + p->tam.y / 2 > 3.0f) dibujar_almenas(p->centro, p->tam); //solo los muros altos de la torre
            }
        }

        for (int i = 0; i < n->num_antorchas; i++) dibujar_antorcha(&n->antorchas[i]);
        for (int i = 0; i < n->num_estandartes; i++) dibujar_estandarte(&n->estandartes[i]);
        if (n->tiene_salida && n->salida == SALIDA_ESCALERA) dibujar_escalera(n->pos_salida, n->dir_salida);
        if (n->tiene_palanca) dibujar_palanca(n->pos_palanca);
        for (int i = 0; i < n->num_pociones; i++)
        {
            if (!pocion_tomada[i]) dibujar_pocion(n->pociones[i]);
        }

        caballero_dibujar(&heroe.anim, (Vector3){heroe.pos.x, 0.0f, heroe.pos.z}, &mascara_heroe);

        if (enemigo_nivel.vivo)
        {
            float t = enemigo_nivel.tam;
            luz_caja(enemigo_nivel.pos, (Vector3){t, t, t}, (Texture2D){0}, enemigo_nivel.color, MAT_ACERO);
        }

    EndMode3D();

    texto_dibujar("WASD: moverse   P: pausa", 10, 10, 20, RAYWHITE);
    texto_dibujar(n->nombre, ANCHO_VENTANA / 2 - texto_medir(n->nombre, 24) / 2, 12, 24, (Color){255, 220, 150, 255});

    //El aviso se desvanece en el ultimo segundo
    if (aviso_tiempo > 0.0f && aviso_texto != NULL)
    {
        float alfa = aviso_tiempo < 1.0f ? aviso_tiempo : 1.0f;
        int ancho = texto_medir(aviso_texto, 28);
        DrawRectangle(ANCHO_VENTANA / 2 - ancho / 2 - 16, 60, ancho + 32, 44, Fade(BLACK, 0.6f * alfa));
        texto_dibujar(aviso_texto, ANCHO_VENTANA / 2 - ancho / 2, 68, 28, Fade(RAYWHITE, alfa));
    }

    dibujar_hud(20.0f, 45.0f);
    dibujar_cronometro();
}
