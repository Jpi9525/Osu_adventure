/*
    El combate de ritmo de la historia: la musica, empezar/ganar/perder, el espadazo, los ataques del enemigo y los retratos
    Las notas, calificar y el puntaje estan en ritmo.c (los comparte con el modo libre)
*/
#include "juego.h"

static Enemigo *enemigo_actual = NULL; //contra quien estamos peleando

//La cancion (su tiempo es el reloj del ritmo)
static Music musica_combate;
static int musica_cargada = 0;
static int musica_pausada = 0;

//Retratos del combate y sus caras (para las colisiones)
static const Rectangle MARCO_ENEMIGO = {40, 40, 320, 300};
static const Rectangle MARCO_HEROE = {90, 430, 220, 190};
static const Vector2 CARA_ENEMIGO = {200, 180};
static const float RADIO_CARA_ENEMIGO = 96.0f;
static const Vector2 CARA_HEROE = {200, 515};
static const float RADIO_CARA_HEROE = 60.0f;
//Area donde aparecen los circulos
static const Rectangle AREA_RITMO = {420, 40, 820, 640};


//Ataques del enemigo (arreglo fijo, cada uno usa una casilla libre)
static Ataque ataques[MAX_ATAQUES];
//Espadazo del heroe
static float tiempo_tajo = -1.0f; //-1 = no hay espadazo
static int tajo_pego = 0;
static float marca_corte = 0.0f;

//Cuanto le dura la expresion a cada cara y la sacudida de los retratos al recibir golpe
static float tiempo_expresion = 0.0f;
static float tiempo_expresion_brujo = 0.0f;
static float sacudida_enemigo = 0.0f;
static float sacudida_heroe = 0.0f;


//Empezar y terminar un combate
//Detiene la cancion y libera su memoria
void detener_musica(void)
{
    if (musica_cargada)
    {
        StopMusicStream(musica_combate);
        UnloadMusicStream(musica_combate);
        musica_cargada = 0;
    }
}

//Carga la cancion y la pone desde el inicio
void empezar_musica(const char *archivo)
{
    detener_musica();

    musica_combate = LoadMusicStream(archivo);
    musica_cargada = IsAudioDeviceReady() && IsMusicValid(musica_combate);
    musica_pausada = 0;

    //Si se pudo leer el archivo pero no hay bocinas, se libera de una vez (si no, se quedaba la memoria)
    if (!musica_cargada && IsMusicValid(musica_combate)) UnloadMusicStream(musica_combate);

    if (musica_cargada)
    {
        musica_combate.looping = false;
        PlayMusicStream(musica_combate);
    }
}

//Antes del primer combate se muestra el tutorial
void iniciar_tutorial(Enemigo *enemigo)
{
    enemigo_tutorial = enemigo;
    pantalla_tutorial = 0;
    tiempo_tutorial = 0.0f;
    pila_push(&pila, ESTADO_TUTORIAL);
}

//Reinicia todo el combate y mete COMBATE a la pila
void iniciar_combate(Enemigo *enemigo)
{
    enemigo_actual = enemigo;

    ritmo_iniciar(&ritmo, enemigo->partitura, RADIO_NOTA, AREA_MAPA); //las notas se dibujan donde dice la partitura

    for (int i = 0; i < MAX_ATAQUES; i++) ataques[i].activo = 0;

    rostro_poner_expresion(&mascara_heroe, EXPRESION_SERIA);
    tiempo_expresion = 0.0f;
    rostro_dibujar_en_lienzo(&mascara_heroe, 0.0f);
    rostro_poner_expresion(&cara_brujo, EXPRESION_SERIA);
    tiempo_expresion_brujo = 0.0f;
    tiempo_tajo = -1.0f;
    marca_corte = 0.0f;
    sacudida_enemigo = 0.0f;
    sacudida_heroe = 0.0f;
    empezar_musica(enemigo->partitura->archivo_musica);

    pila_push(&pila, ESTADO_COMBATE);
}

//Mete la pantalla de resultado encima de la pila
void mostrar_resultado(int gano, int con_puntos)
{
    resultado_gano = gano;
    resultado_con_puntos = con_puntos;
    tiempo_resultado = 0.0f;
    pila_push(&pila, ESTADO_RESULTADO);
}

//Guarda el resultado del nivel actual en la partida (para el JSON)
void guardar_resultado_nivel(int gano)
{
    ResultadoNivel r;
    snprintf(r.nivel_id, sizeof(r.nivel_id), "%s", nivel_actual->id);
    r.perfectos = ritmo.perfectos;
    r.buenos = ritmo.buenos;
    r.fallos = ritmo.fallos;
    r.puntaje = ritmo_puntaje(&ritmo);
    r.precision = ritmo_precision(&ritmo);
    snprintf(r.calificacion, sizeof(r.calificacion), "%s", ritmo_calificacion(r.precision));
    r.tiempo_seg = tiempo_nivel;
    r.completado = gano;
    partida_agregar_nivel(r);
}

//Con cuenta: el puente sube el JSON a la base de datos. Si falla, el JSON se queda en la compu
void subir_partida(void)
{
    if (!cuenta_activa())
    {
        snprintf(mensaje_subida, sizeof(mensaje_subida), "Invitado: la partida solo se guarda en esta compu");
    }
    else if (cuenta_subir_partida(archivo_partida))
    {
        snprintf(mensaje_subida, sizeof(mensaje_subida), "Subida a tu cuenta: %s", cuenta_mensaje());
    }
    else
    {
        snprintf(mensaje_subida, sizeof(mensaje_subida), "No se pudo subir (%s), subela despues en la pagina", cuenta_mensaje());
    }
}

//Termino la cancion y el heroe sigue vivo: el enemigo desaparece
void ganar_combate(void)
{
    detener_musica();
    guardar_resultado_nivel(1);
    archivo_partida = NULL;
    enemigo_actual->vivo = 0;
    resultado_enemigo = enemigo_actual->nombre;
    enemigo_actual = NULL;
    pila_pop(&pila);

    //Si era el ultimo nivel: despues del resultado va la cinematica final y luego el menu
    if (nivel_actual != NULL && nivel_actual->siguiente == NULL)
    {
        pila_vaciar(&pila);
        pila_push(&pila, ESTADO_MENU);
        pila_push(&pila, ESTADO_CINEMATICA);
        cinematica_final = 1;
        cinematica_empezar(1);
        archivo_partida = partida_exportar(1, tiempo_partida); //termino la historia: se guarda la partida
        subir_partida();
    }
    mostrar_resultado(1, 1);
}

//Se acabo la vida: regresa al menu
void perder_combate(void)
{
    detener_musica();
    guardar_resultado_nivel(0);
    archivo_partida = partida_exportar(0, tiempo_partida); //perdio: tambien se guarda (cuenta como derrota)
    subir_partida();
    resultado_enemigo = enemigo_actual->nombre;
    enemigo_actual = NULL;
    pila_vaciar(&pila);
    pila_push(&pila, ESTADO_MENU);
    mostrar_resultado(0, 1);
}


//Estado: COMBATE
//Cambia la expresion de la mascara por un rato
void cambiar_expresion_heroe(Expresion e, float duracion)
{
    rostro_poner_expresion(&mascara_heroe, e);
    tiempo_expresion = duracion;
}

//Lo mismo para la cara del brujo (solo si el enemigo es el brujo)
void cambiar_expresion_brujo(Expresion e, float duracion)
{
    if (enemigo_actual == NULL || !enemigo_actual->es_brujo) return;
    rostro_poner_expresion(&cara_brujo, e);
    tiempo_expresion_brujo = duracion;
}

//Cuanto sube el retrato del heroe en la embestida
float desplazamiento_heroe(void)
{
    if (tiempo_tajo < 0.0f) return 0.0f;

    if (tiempo_tajo < TAJO_SUBIDA)
    {
        return -TAJO_ALTURA * (tiempo_tajo / TAJO_SUBIDA);
    }
    if (tiempo_tajo < TAJO_SUBIDA + TAJO_CORTE)
    {
        return -TAJO_ALTURA;
    }
    float t = (tiempo_tajo - TAJO_SUBIDA - TAJO_CORTE) / TAJO_REGRESO;
    if (t > 1.0f) t = 1.0f;
    return -TAJO_ALTURA * (1.0f - t);
}

//Centro de la cara del heroe ahorita
Vector2 cara_heroe_actual(void)
{
    return (Vector2){CARA_HEROE.x, CARA_HEROE.y + desplazamiento_heroe()};
}

//Angulo de la espada durante el corte
float angulo_espada(void)
{
    float t = (tiempo_tajo - TAJO_SUBIDA) / TAJO_CORTE;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return -ANGULO_TAJO + 2.0f * ANGULO_TAJO * t;
}

//De donde sale la espada
Vector2 mano_heroe(void)
{
    Vector2 cara = cara_heroe_actual();
    return (Vector2){cara.x, cara.y - RADIO_CARA_HEROE};
}

//Punta de la espada (para la colision)
Vector2 punta_espada(void)
{
    Vector2 mano = mano_heroe();
    float a = angulo_espada() * DEG2RAD;
    return (Vector2){mano.x + sinf(a) * LARGO_ESPADA, mano.y - cosf(a) * LARGO_ESPADA};
}

//Empieza un espadazo
void iniciar_tajo(void)
{
    tiempo_tajo = 0.0f;
    tajo_pego = 0;
}

//Lanza el ataque del enemigo actual en casillas libres del arreglo
void lanzar_ataque_enemigo(int dano_medios)
{
    TipoAtaque tipo = enemigo_actual->tipo_ataque;

    int cuantos = (tipo == ATAQUE_BALLESTA) ? 2 : 1; //la ballesta lanza 2 flechas

    for (int n = 0; n < cuantos; n++)
    {
        int libre = -1;
        for (int i = 0; i < MAX_ATAQUES; i++)
        {
            if (!ataques[i].activo) { libre = i; break; }
        }

        int dano = dano_medios;
        if (tipo == ATAQUE_BALLESTA) dano = (n == 0) ? (dano_medios + 1) / 2 : dano_medios / 2;

        //Sin casilla libre el dano se aplica directo
        if (libre == -1)
        {
            heroe.vida_medios -= dano;
            continue;
        }

        Ataque *a = &ataques[libre];
        a->tipo = tipo;
        a->inicio = (Vector2){CARA_ENEMIGO.x, CARA_ENEMIGO.y + RADIO_CARA_ENEMIGO * 0.5f};
        a->pos = a->inicio;
        a->t = 0.0f;
        a->dano_medios = dano;
        a->activo = 1;

        if (tipo == ATAQUE_LANZA)
        {
            a->velocidad = 450.0f;
            a->espera = 0.0f;
        }
        else if (tipo == ATAQUE_BALLESTA)
        {
            a->velocidad = 900.0f;
            a->espera = 0.12f * n;
        }
        else
        {
            a->velocidad = 380.0f;
            a->espera = 0.25f;
        }
    }
}

//Mueve el espadazo y los ataques y revisa colisiones
void actualizar_ataques(float dt)
{
    if (tiempo_tajo >= 0.0f)
    {
        tiempo_tajo += dt;

        int cortando = tiempo_tajo >= TAJO_SUBIDA && tiempo_tajo <= TAJO_SUBIDA + TAJO_CORTE;
        if (cortando && !tajo_pego && CheckCollisionPointCircle(punta_espada(), CARA_ENEMIGO, RADIO_CARA_ENEMIGO))
        {
            tajo_pego = 1;
            sacudida_enemigo = DURACION_SACUDIDA;
            marca_corte = 0.35f;
        }

        if (tiempo_tajo > TAJO_SUBIDA + TAJO_CORTE + TAJO_REGRESO) tiempo_tajo = -1.0f;
    }

    //El dano se aplica cuando el ataque llega a la cara del heroe
    Vector2 cara_heroe = cara_heroe_actual();
    for (int i = 0; i < MAX_ATAQUES; i++)
    {
        Ataque *a = &ataques[i];
        if (!a->activo) continue;

        if (a->espera > 0.0f)
        {
            a->espera -= dt;
            continue;
        }

        a->t += dt;
        a->pos.y = a->inicio.y + a->velocidad * a->t;
        a->pos.x = a->inicio.x;
        if (a->tipo == ATAQUE_ORBE)
        {
            a->pos.x += sinf(a->t * 12.0f) * 40.0f;
        }

        float radio = (a->tipo == ATAQUE_ORBE) ? 14.0f : 6.0f;
        if (CheckCollisionCircles(a->pos, radio, cara_heroe, RADIO_CARA_HEROE))
        {
            a->activo = 0;
            sacudida_heroe = DURACION_SACUDIDA;
            heroe.vida_medios -= a->dano_medios;
            cambiar_expresion_heroe(EXPRESION_TRISTE, 0.7f);
        }
    }

    if (sacudida_enemigo > 0.0f) sacudida_enemigo -= dt;
    if (sacudida_heroe > 0.0f) sacudida_heroe -= dt;
    if (marca_corte > 0.0f) marca_corte -= dt;
}

//Lo que pasa en el combate segun la nota: 0 = perfecto, 1 = bien, 2 = fallo
void efectos_nota(int tipo)
{
    if (tipo == 0)
    {
        iniciar_tajo();
        cambiar_expresion_heroe(EXPRESION_FELIZ, 0.5f);
        cambiar_expresion_brujo(EXPRESION_TRISTE, 0.6f);
    }
    else if (tipo == 1)
    {
        iniciar_tajo();
        lanzar_ataque_enemigo(1);
        cambiar_expresion_heroe(EXPRESION_ENOJADA, 0.5f);
        cambiar_expresion_brujo(EXPRESION_ENOJADA, 0.6f);
    }
    else
    {
        lanzar_ataque_enemigo(2);
        cambiar_expresion_brujo(EXPRESION_FELIZ, 0.8f); //el brujo se rie cuando fallas
    }
}

//Cancion, clics, ataques, mascara y notas perdidas
void actualizar_combate(float dt)
{
    if (musica_pausada && musica_cargada)
    {
        ResumeMusicStream(musica_combate);
        musica_pausada = 0;
    }

    if (IsKeyPressed(KEY_P))
    {
        if (musica_cargada) PauseMusicStream(musica_combate);
        musica_pausada = 1;
        pila_push(&pila, ESTADO_PAUSA);
        return;
    }

    tiempo_partida += dt;
    tiempo_nivel += dt;

    if (musica_cargada)
    {
        UpdateMusicStream(musica_combate);

        //Termino la cancion: ganamos
        if (!IsMusicStreamPlaying(musica_combate))
        {
            ganar_combate();
            return;
        }

        ritmo.tiempo = GetMusicTimePlayed(musica_combate); //el reloj del combate es la cancion
    }
    else
    {
        ritmo.tiempo += dt;

        //Sin cancion: se gana 2 segundos despues de la ultima nota
        float fin = ritmo.partitura->num_notas > 0 ? ritmo_ultima(&ritmo) + 2.0f : 5.0f;
        if (ritmo.tiempo > fin)
        {
            ganar_combate();
            return;
        }
    }

    int tipo = ritmo_clic(&ritmo); //cuenta la nota; aqui solo van el espadazo, el ataque y las caras
    if (tipo >= 0) efectos_nota(tipo);

    actualizar_ataques(dt);

    if (tiempo_expresion > 0.0f)
    {
        tiempo_expresion -= dt;
        if (tiempo_expresion <= 0.0f) rostro_poner_expresion(&mascara_heroe, EXPRESION_SERIA);
    }
    rostro_actualizar(&mascara_heroe, dt);
    rostro_dibujar_en_lienzo(&mascara_heroe, sinf(ritmo.tiempo * 1.5f) * 12.0f);

    if (enemigo_actual->es_brujo)
    {
        if (tiempo_expresion_brujo > 0.0f)
        {
            tiempo_expresion_brujo -= dt;
            if (tiempo_expresion_brujo <= 0.0f) rostro_poner_expresion(&cara_brujo, EXPRESION_SERIA);
        }
        rostro_actualizar(&cara_brujo, dt);
        rostro_dibujar_en_lienzo(&cara_brujo, sinf(ritmo.tiempo * 1.1f) * 15.0f);
    }

    //Notas que ya pasaron sin clic cuentan como fallo
    while (ritmo_perdida(&ritmo)) efectos_nota(2);

    if (heroe.vida_medios <= 0)
    {
        perder_combate();
    }
}

//Dibuja la espada en arco
void dibujar_tajo(void)
{
    if (marca_corte > 0.0f)
    {
        float alpha = marca_corte / 0.35f;
        Vector2 desde = {CARA_ENEMIGO.x - 70, CARA_ENEMIGO.y - 55};
        Vector2 hasta = {CARA_ENEMIGO.x + 70, CARA_ENEMIGO.y + 55};
        DrawLineEx(desde, hasta, 8, Fade(RED, alpha));
        DrawLineEx(desde, hasta, 3, Fade(RAYWHITE, alpha));
    }

    if (tiempo_tajo < 0.0f || tiempo_tajo > TAJO_SUBIDA + TAJO_CORTE) return;

    Vector2 mano = mano_heroe();
    float angulo = angulo_espada();

    Rectangle hoja = {mano.x, mano.y, 12, LARGO_ESPADA};
    DrawRectanglePro(hoja, (Vector2){6, LARGO_ESPADA}, angulo, (Color){220, 225, 235, 255});
    Rectangle guarda = {mano.x, mano.y, 44, 8};
    DrawRectanglePro(guarda, (Vector2){22, 4}, angulo, GOLD);

    if (tiempo_tajo >= TAJO_SUBIDA)
    {
        DrawRing(mano, LARGO_ESPADA - 10, LARGO_ESPADA, 270 - ANGULO_TAJO, 270 + angulo, 30, Fade(SKYBLUE, 0.5f));
    }
}

//Lanza, flechas u orbe
void dibujar_ataques_enemigo(void)
{
    for (int i = 0; i < MAX_ATAQUES; i++)
    {
        const Ataque *a = &ataques[i];
        if (!a->activo) continue;

        Vector2 p = a->pos;

        if (a->espera > 0.0f)
        {
            if (a->tipo == ATAQUE_ORBE)
            {
                float r = 14.0f + a->espera * 120.0f;
                DrawRing(p, r - 3, r, 0, 360, 40, Fade((Color){170, 80, 220, 255}, 0.8f));
            }
            continue;
        }

        if (a->tipo == ATAQUE_LANZA)
        {
            DrawLineEx((Vector2){p.x, p.y - 90}, (Vector2){p.x, p.y - 14}, 6, (Color){130, 90, 50, 255});
            DrawTriangle((Vector2){p.x - 9, p.y - 16}, p, (Vector2){p.x + 9, p.y - 16}, LIGHTGRAY);
        }
        else if (a->tipo == ATAQUE_BALLESTA)
        {
            DrawLineEx((Vector2){p.x, p.y - 45}, (Vector2){p.x, p.y - 8}, 3, BEIGE);
            DrawTriangle((Vector2){p.x - 5, p.y - 10}, p, (Vector2){p.x + 5, p.y - 10}, LIGHTGRAY);
            DrawLineEx((Vector2){p.x, p.y - 45}, (Vector2){p.x - 6, p.y - 54}, 2, RED);
            DrawLineEx((Vector2){p.x, p.y - 45}, (Vector2){p.x + 6, p.y - 54}, 2, RED);
        }
        else
        {
            Color morado = (Color){170, 80, 220, 255};
            for (int k = 4; k >= 1; k--)
            {
                float tk = a->t - k * 0.03f;
                if (tk < 0.0f) continue;
                Vector2 atras = {a->inicio.x + sinf(tk * 12.0f) * 40.0f, a->inicio.y + a->velocidad * tk};
                DrawCircleV(atras, 14.0f * (1.0f - 0.15f * k), Fade(morado, 0.5f - 0.1f * k));
            }
            DrawCircleV(p, 14.0f, morado);
            DrawCircleV(p, 6.0f, (Color){240, 210, 255, 255});
        }
    }
}

//Marco con el nombre y la cara (el rostro 3D o un circulo)
void dibujar_retrato(Rectangle r, const char *nombre, Color color_cara, const Rostro *cara)
{
    DrawRectangleRec(r, (Color){25, 25, 35, 255});
    DrawRectangleLinesEx(r, 3, PINK);

    float cx = r.x + r.width / 2;
    float cy = r.y + r.height / 2 - 10;
    float radio = r.height * 0.32f;

    if (cara != NULL)
    {
        float lado = r.height * 0.85f;
        Rectangle origen = {0, 0, (float)cara->lienzo.texture.width, -(float)cara->lienzo.texture.height};
        Rectangle destino = {cx - lado / 2, cy - lado / 2, lado, lado};
        DrawTexturePro(cara->lienzo.texture, origen, destino, (Vector2){0, 0}, 0.0f, WHITE);
    }
    else
    {
        DrawCircle((int)cx, (int)cy, radio, color_cara);
        DrawCircle((int)(cx - radio * 0.35f), (int)(cy - radio * 0.15f), radio * 0.12f, BLACK);
        DrawCircle((int)(cx + radio * 0.35f), (int)(cy - radio * 0.15f), radio * 0.12f, BLACK);
    }

    texto_dibujar(nombre, (int)(cx - texto_medir(nombre, 22) / 2), (int)(r.y + r.height - 28), 22, RAYWHITE);
}

//Retratos, barra del tiempo, notas, ataques y HUD
void dibujar_combate(void)
{
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){35, 20, 45, 255});

    Rectangle marco_enemigo = MARCO_ENEMIGO;
    Rectangle marco_heroe = MARCO_HEROE;
    marco_heroe.y += desplazamiento_heroe();
    if (sacudida_enemigo > 0.0f) marco_enemigo.x += sinf(sacudida_enemigo * 80.0f) * 8.0f * (sacudida_enemigo / DURACION_SACUDIDA);
    if (sacudida_heroe > 0.0f) marco_heroe.x += sinf(sacudida_heroe * 80.0f) * 8.0f * (sacudida_heroe / DURACION_SACUDIDA);
    dibujar_retrato(marco_enemigo, enemigo_actual->nombre, enemigo_actual->color, enemigo_actual->es_brujo ? &cara_brujo : NULL);

    if (sacudida_enemigo > 0.0f) DrawRectangleRec(marco_enemigo, Fade(RED, 0.35f * sacudida_enemigo / DURACION_SACUDIDA));

    Rectangle barra = {40, 355, 320, 22};
    float duracion = musica_cargada ? GetMusicTimeLength(musica_combate) : 0.0f;
    float proporcion = (duracion > 0.0f) ? ritmo.tiempo / duracion : 0.0f;
    if (proporcion > 1.0f) proporcion = 1.0f;
    DrawRectangleRec(barra, (Color){70, 70, 80, 255});
    DrawRectangle((int)barra.x, (int)barra.y, (int)(barra.width * proporcion), (int)barra.height, PINK);
    DrawRectangleLinesEx(barra, 2, RAYWHITE);

    int seg = (int)ritmo.tiempo;
    int seg_total = (int)duracion;
    const char *texto_tiempo = TextFormat("%d:%02d / %d:%02d", seg / 60, seg % 60, seg_total / 60, seg_total % 60);
    texto_dibujar(texto_tiempo, (int)(barra.x + barra.width / 2 - texto_medir(texto_tiempo, 20) / 2), (int)barra.y + 2, 20, RAYWHITE);

    dibujar_retrato(marco_heroe, "Heroe", (Color){200, 60, 60, 255}, &mascara_heroe);
    if (sacudida_heroe > 0.0f) DrawRectangleRec(marco_heroe, Fade(RED, 0.35f * sacudida_heroe / DURACION_SACUDIDA));

    dibujar_hud(90.0f, 635.0f);
    dibujar_cronometro();

    dibujar_ataques_enemigo();
    dibujar_tajo();

    DrawRectangleRec(AREA_RITMO, (Color){20, 12, 28, 255});
    DrawRectangleLinesEx(AREA_RITMO, 3, PINK);

    BeginScissorMode((int)AREA_RITMO.x, (int)AREA_RITMO.y, (int)AREA_RITMO.width, (int)AREA_RITMO.height);
        ritmo_dibujar(&ritmo);
    EndScissorMode();

    if (ritmo.partitura->num_notas > 0 && ritmo.tiempo < ritmo_tiempo_nota(&ritmo, 0) - TIEMPO_APARICION)
    {
        const char *aviso = "Preparate...";
        texto_dibujar(aviso, (int)(AREA_RITMO.x + AREA_RITMO.width / 2 - texto_medir(aviso, 40) / 2), 330, 40, RAYWHITE);
    }

    texto_dibujar(TextFormat("Perfectos: %d   Bien: %d   Fallos: %d", ritmo.perfectos, ritmo.buenos, ritmo.fallos), (int)AREA_RITMO.x + 15, (int)AREA_RITMO.y + 12, 20, RAYWHITE);
    texto_dibujar("Clic / Z / X: picar   P: pausa", (int)AREA_RITMO.x + 15, (int)AREA_RITMO.y + 36, 20, GRAY);

    if (!musica_cargada)
    {
        texto_dibujar(TextFormat("No se encontro la cancion: %s", enemigo_actual->partitura->archivo_musica),
                 (int)AREA_RITMO.x + 15, (int)(AREA_RITMO.y + AREA_RITMO.height) - 35, 20, RED);
    }
}
