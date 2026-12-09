/*
    Las pantallas que no son el mapa ni el combate: tutorial, resultado, pausa, menu y nombre (con cuenta o invitado)
*/
#include "juego.h"

//Los textos del tutorial
static const PantallaTutorial PANTALLAS_TUTORIAL[NUM_PANTALLAS_TUTORIAL] =
{
    {"Cada enemigo te reta a una cancion", "Si sobrevives hasta que termine, el enemigo cae", "La barra rosa te dice cuanto falta"},
    {"Pica los circulos", "Cuando el anillo toque el circulo, da clic encima", "Tambien puedes apuntar con el mouse y picar con Z o X"},
    {"Entre mas exacto, mejor", "Perfecto no te quita vida, bien te quita medio corazon", "y si fallas o lo dejas pasar pierdes un corazon completo"},
    {"Cuida tus corazones", "Tienes 5 corazones para toda la cancion", "Si se acaban antes de que termine, pierdes"},
    {"Listo?", "La cancion del tutorial es lenta y suena una campanita", "justo cuando hay que picar. Suerte!"}
};

//Menu
static const char *OPCIONES_MENU[NUM_OPCIONES] = {"Iniciar historia", "Jugar", "Modo libre", "Salir"};
static int opcion_menu = 0;

//Pantalla del nombre: usuario y contrasena
static int largo_nombre = 0;
static int nombre_con_cinematica = 0; //1 = despues del nombre va la cinematica de inicio
static int nombre_para_libre = 0; //1 = despues del nombre va el modo libre
static char clave_jugador[64] = ""; //solo mientras se escribe, despues se borra
static int largo_clave = 0;
static int campo_nombre = 0; //0 = usuario, 1 = contrasena
static int hay_puente = 0; //1 = existe puente.txt (se puede entrar con cuenta)
static int conectando = 0; //1 = en el siguiente frame se llama al puente
static char error_nombre[256] = "";


//Estado: TUTORIAL
//Sale del tutorial y empieza el combate
void terminar_tutorial(void)
{
    tutorial_visto = 1;
    pila_pop(&pila);
    iniciar_combate(enemigo_tutorial);
    enemigo_tutorial = NULL;
}

//Cambiar de pantalla con clic o saltar con S
void actualizar_tutorial(float dt)
{
    tiempo_tutorial += dt;

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        if (pantalla_tutorial < NUM_PANTALLAS_TUTORIAL - 1)
        {
            pantalla_tutorial++;
            tiempo_tutorial = 0.0f;
        }
        else
        {
            terminar_tutorial();
        }
    }
    else if (IsKeyPressed(KEY_BACKSPACE) && pantalla_tutorial > 0)
    {
        pantalla_tutorial--;
        tiempo_tutorial = 0.0f;
    }
    else if (IsKeyPressed(KEY_S))
    {
        terminar_tutorial();
    }
}

//Circulo de ejemplo para las animaciones
void dibujar_circulo_ejemplo(Vector2 pos, float progreso)
{
    float radio_anillo = RADIO_NOTA * 3.0f + (RADIO_NOTA - RADIO_NOTA * 3.0f) * progreso;
    DrawCircleV(pos, RADIO_NOTA, Fade(PINK, progreso));
    DrawCircleLinesV(pos, RADIO_NOTA, Fade(RAYWHITE, progreso));
    DrawRing(pos, radio_anillo - 3, radio_anillo, 0, 360, 40, Fade(RAYWHITE, progreso));
}

//Animacion de cada pantalla
void dibujar_demo_tutorial(int pantalla, float t, float cx, float cy)
{
    if (pantalla == 0)
    {
        float proporcion = fmodf(t, 4.0f) / 4.0f;
        Rectangle barra = {cx - 250, cy - 15, 500, 30};
        DrawRectangleRec(barra, (Color){70, 70, 80, 255});
        DrawRectangle((int)barra.x, (int)barra.y, (int)(barra.width * proporcion), (int)barra.height, PINK);
        DrawRectangleLinesEx(barra, 2, RAYWHITE);

        if (proporcion > 0.85f)
        {
            const char *texto = "Enemigo derrotado!";
            texto_dibujar(texto, (int)(cx - texto_medir(texto, 30) / 2), (int)(cy + 35), 30, SKYBLUE);
        }
    }
    else if (pantalla == 1)
    {
        float ciclo = fmodf(t, 2.0f);
        float progreso = ciclo / 1.5f;
        if (progreso > 1.0f) progreso = 1.0f;

        Vector2 pos = {cx, cy};
        if (ciclo < 1.5f)
        {
            dibujar_circulo_ejemplo(pos, progreso);
        }
        else
        {
            float d = (ciclo - 1.5f) / 0.5f;
            DrawCircleLinesV(pos, RADIO_NOTA + d * 40, Fade(SKYBLUE, 1.0f - d));
            texto_dibujar("PERFECTO", (int)(cx - texto_medir("PERFECTO", 30) / 2), (int)(cy - RADIO_NOTA - 40 - d * 20), 30, Fade(SKYBLUE, 1.0f - d));
        }

        DrawTriangle((Vector2){cx + 10, cy + 5}, (Vector2){cx + 14, cy + 30}, (Vector2){cx + 28, cy + 22}, RAYWHITE);
    }
    else if (pantalla == 2)
    {
        const char *nombres[3] = {"PERFECTO", "BIEN", "FALLO"};
        const char *efectos[3] = {"no pierdes vida", "-1/2 corazon", "-1 corazon"};
        Color colores[3] = {SKYBLUE, GREEN, RED};
        int medios_que_quedan[3] = {2, 1, 0};

        for (int i = 0; i < 3; i++)
        {
            float x = cx + (i - 1) * 230;
            texto_dibujar(nombres[i], (int)(x - texto_medir(nombres[i], 30) / 2), (int)(cy - 60), 30, colores[i]);

            dibujar_corazon_vida(x - 18, cy - 10, 36, medios_que_quedan[i]);

            texto_dibujar(efectos[i], (int)(x - texto_medir(efectos[i], 20) / 2), (int)(cy + 40), 20, LIGHTGRAY);
        }
    }
    else if (pantalla == 3)
    {
        int medios = VIDA_MAX_MEDIOS - ((int)(t * 2.0f) % (VIDA_MAX_MEDIOS + 1));
        float ancho = 5 * 36 + 4 * 8;
        dibujar_vidas(cx - ancho / 2, cy - 18, medios);

        if (medios == 0)
        {
            texto_dibujar("Perdiste", (int)(cx - texto_medir("Perdiste", 30) / 2), (int)(cy + 35), 30, RED);
        }
    }
    else
    {
        float latido = fmodf(t, 0.6f) / 0.6f;
        float radio = RADIO_NOTA * (1.0f + 0.25f * (1.0f - latido));
        DrawCircleV((Vector2){cx, cy}, radio, PINK);
        texto_dibujar("GO", (int)(cx - texto_medir("GO", 40) / 2), (int)(cy - 20), 40, RAYWHITE);
    }
}

//Titulo, explicacion y animacion
void dibujar_tutorial(void)
{
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){35, 20, 45, 255});

    Rectangle panel = {190, 90, 900, 540};
    DrawRectangleRec(panel, (Color){20, 12, 28, 255});
    DrawRectangleLinesEx(panel, 3, PINK);

    float alpha = tiempo_tutorial / 0.3f;
    if (alpha > 1.0f) alpha = 1.0f;

    const PantallaTutorial *p = &PANTALLAS_TUTORIAL[pantalla_tutorial];
    float cx = panel.x + panel.width / 2;

    texto_dibujar("TUTORIAL", (int)(cx - texto_medir("TUTORIAL", 20) / 2), (int)panel.y + 20, 20, GRAY);
    texto_dibujar(p->titulo, (int)(cx - texto_medir(p->titulo, 40) / 2), (int)panel.y + 55, 40, Fade(PINK, alpha));
    texto_dibujar(p->linea1, (int)(cx - texto_medir(p->linea1, 24) / 2), (int)panel.y + 120, 24, Fade(RAYWHITE, alpha));
    texto_dibujar(p->linea2, (int)(cx - texto_medir(p->linea2, 24) / 2), (int)panel.y + 155, 24, Fade(RAYWHITE, alpha));

    dibujar_demo_tutorial(pantalla_tutorial, tiempo_tutorial, cx, panel.y + 320);

    for (int i = 0; i < NUM_PANTALLAS_TUTORIAL; i++)
    {
        float x = cx + (i - (NUM_PANTALLAS_TUTORIAL - 1) / 2.0f) * 30;
        DrawCircle((int)x, (int)(panel.y + panel.height - 70), 7, (i == pantalla_tutorial) ? PINK : (Color){80, 80, 95, 255});
    }

    const char *ayuda = (pantalla_tutorial == NUM_PANTALLAS_TUTORIAL - 1)
        ? "Enter: empezar el combate   Retroceso: anterior"
        : "Enter o clic: siguiente   Retroceso: anterior   S: saltar";
    texto_dibujar(ayuda, (int)(cx - texto_medir(ayuda, 20) / 2), (int)(panel.y + panel.height - 40), 20, GRAY);
}


//Estado: RESULTADO

//Se cierra con clic despues de 1 segundo
void actualizar_resultado(float dt)
{
    tiempo_resultado += dt;

    if (tiempo_resultado < 1.0f) return;

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
    {
        pila_pop(&pila);
    }
}

//Un renglon de la tabla que aparece poco a poco
void dibujar_renglon(const char *nombre, const char *valor, Color color, float y, float aparece)
{
    float alpha = (tiempo_resultado - aparece) / 0.3f;
    if (alpha <= 0.0f) return;
    if (alpha > 1.0f) alpha = 1.0f;

    texto_dibujar(nombre, 420, (int)y, 30, Fade(LIGHTGRAY, alpha));
    texto_dibujar(valor, 760 - texto_medir(valor, 30), (int)y, 30, Fade(color, alpha));
}

//Victoria o derrota con el puntaje
void dibujar_resultado(void)
{
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){35, 20, 45, 255});

    float t = tiempo_resultado / 0.5f;
    if (t > 1.0f) t = 1.0f;
    const char *titulo = resultado_gano ? "VICTORIA" : "DERROTA";
    Color color_titulo = resultado_gano ? SKYBLUE : RED;
    int y_titulo = (int)(60 + 30 * t);
    texto_dibujar(titulo, ANCHO_VENTANA / 2 - texto_medir(titulo, 80) / 2, y_titulo, 80, Fade(color_titulo, t));

    const char *sub;
    if (!resultado_con_puntos) sub = "Te quedaste sin corazones";
    else if (resultado_gano) sub = TextFormat("Derrotaste a %s", resultado_enemigo);
    else sub = TextFormat("%s te derroto", resultado_enemigo);
    texto_dibujar(sub, ANCHO_VENTANA / 2 - texto_medir(sub, 28) / 2, 190, 28, Fade(RAYWHITE, t));

    if (resultado_con_puntos)
    {
        float precision = ritmo_precision(&ritmo);
        dibujar_renglon("Perfectos", TextFormat("%d", ritmo.perfectos), SKYBLUE, 270, 0.6f);
        dibujar_renglon("Bien", TextFormat("%d", ritmo.buenos), GREEN, 315, 0.85f);
        dibujar_renglon("Fallos", TextFormat("%d", ritmo.fallos), RED, 360, 1.1f);
        dibujar_renglon("Puntaje", TextFormat("%d", ritmo_puntaje(&ritmo)), PINK, 425, 1.35f);
        dibujar_renglon("Precision", TextFormat("%.1f%%", precision), PINK, 470, 1.6f);

        float a = (tiempo_resultado - 1.9f) / 0.3f;
        if (a > 0.0f)
        {
            if (a > 1.0f) a = 1.0f;
            const char *letra = ritmo_calificacion(precision);
            texto_dibujar("Calificacion", 880 - texto_medir("Calificacion", 24) / 2, 275, 24, Fade(LIGHTGRAY, a));
            texto_dibujar(letra, 880 - texto_medir(letra, 160) / 2, 310, 160, Fade(PINK, a));
        }
    }

    if (archivo_partida != NULL && tiempo_resultado >= 1.0f)
    {
        const char *guardado = TextFormat("Partida guardada en %s", archivo_partida);
        texto_dibujar(guardado, ANCHO_VENTANA / 2 - texto_medir(guardado, 18) / 2, 560, 18, LIGHTGRAY);
        texto_dibujar(mensaje_subida, ANCHO_VENTANA / 2 - texto_medir(mensaje_subida, 18) / 2, 585, 18, cuenta_activa() ? GOLD : GRAY);
    }

    if (tiempo_resultado >= 1.0f)
    {
        const char *ayuda = resultado_gano ? "Enter: continuar" : "Enter: volver al menu";
        texto_dibujar(ayuda, ANCHO_VENTANA / 2 - texto_medir(ayuda, 24) / 2, 600, 24, GRAY);
    }
}


//Estado: PAUSA
void actualizar_pausa(void)
{
    if (IsKeyPressed(KEY_P))
    {
        pila_pop(&pila);
    }
    else if (IsKeyPressed(KEY_M))
    {
        pila_vaciar(&pila);
        pila_push(&pila, ESTADO_MENU);
    }
}

void dibujar_pausa(void)
{
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){0, 0, 0, 160});

    const char *titulo = "PAUSA";
    texto_dibujar(titulo, ANCHO_VENTANA / 2 - texto_medir(titulo, 60) / 2, 280, 60, PINK);

    const char *ayuda = "P: continuar     M: menu principal";
    texto_dibujar(ayuda, ANCHO_VENTANA / 2 - texto_medir(ayuda, 24) / 2, 370, 24, RAYWHITE);
}


//Estado: MENU
//Rectangulo de cada opcion
Rectangle rect_opcion(int i)
{
    return (Rectangle){ANCHO_VENTANA / 2 - 160, 330 + i * 70, 320, 54};
}

//Que hace cada opcion
void elegir_opcion(int opcion)
{
    if (opcion == 0 || opcion == 1 || opcion == 2)
    {
        if (primer_nivel == NULL && opcion != 2) return; //no se pudieron leer los niveles
        nombre_con_cinematica = (opcion == 0); //"Jugar" se salta la cinematica
        nombre_para_libre = (opcion == 2);
        cuenta_salir();
        hay_puente = cuenta_hay_puente();
        campo_nombre = 0;
        largo_clave = 0;
        clave_jugador[0] = '\0';
        error_nombre[0] = '\0';
        pila_push(&pila, ESTADO_NOMBRE);
    }
    else
    {
        salir = 1;
    }
}

//Flechas, Enter o mouse
void actualizar_menu(void)
{
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S))
    {
        opcion_menu = (opcion_menu + 1) % NUM_OPCIONES;
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W))
    {
        opcion_menu = (opcion_menu + NUM_OPCIONES - 1) % NUM_OPCIONES;
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
    {
        elegir_opcion(opcion_menu);
    }

    Vector2 mouse = GetMousePosition();
    for (int i = 0; i < NUM_OPCIONES; i++)
    {
        if (CheckCollisionPointRec(mouse, rect_opcion(i)))
        {
            opcion_menu = i;
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                elegir_opcion(i);
            }
        }
    }
}

void dibujar_menu(void)
{
    const char *titulo = "OSU ADVENTURE";
    texto_dibujar(titulo, ANCHO_VENTANA / 2 - texto_medir(titulo, 70) / 2, 150, 70, PINK);

    const char *subtitulo = "La mascara de la mala suerte";
    texto_dibujar(subtitulo, ANCHO_VENTANA / 2 - texto_medir(subtitulo, 24) / 2, 235, 24, LIGHTGRAY);

    for (int i = 0; i < NUM_OPCIONES; i++)
    {
        Rectangle r = rect_opcion(i);
        int elegida = (i == opcion_menu);

        DrawRectangleRec(r, elegida ? (Color){90, 60, 140, 255} : (Color){50, 50, 65, 255});
        DrawRectangleLinesEx(r, 2, elegida ? PINK : GRAY);

        int ancho_texto = texto_medir(OPCIONES_MENU[i], 28);
        texto_dibujar(OPCIONES_MENU[i], (int)(r.x + r.width / 2 - ancho_texto / 2), (int)(r.y + 13), 28, elegida ? PINK : RAYWHITE);
    }

    if (juego_terminado)
    {
        const char *fin = "Terminaste la historia!";
        texto_dibujar(fin, ANCHO_VENTANA / 2 - texto_medir(fin, 28) / 2, 280, 28, GOLD);
    }
    if (primer_nivel == NULL)
    {
        const char *error = "No se encontraron los niveles en assets/niveles/";
        texto_dibujar(error, ANCHO_VENTANA / 2 - texto_medir(error, 20) / 2, 280, 20, RED);
    }

    texto_dibujar("Flechas o mouse para elegir, Enter para aceptar", 10, ALTO_VENTANA - 30, 20, GRAY);
}


//Estado: NOMBRE
//Usuario: letras, numeros y _ (3 a 20), igual que en la base de datos (pattern ^[A-Za-z0-9_]+$). El espacio se escribe como _
//Contrasena: si se deja vacia se juega como invitado (la partida solo se guarda en la compu)
void empezar_partida(void)
{
    memset(clave_jugador, 0, sizeof(clave_jugador)); //la contrasena ya no se necesita aqui
    largo_clave = 0;
    pila_pop(&pila);
    if (nombre_para_libre)
    {
        pila_push(&pila, ESTADO_LIBRE);
        libre_empezar(nombre_jugador);
        return;
    }
    reiniciar_mundo();
    pila_push(&pila, ESTADO_EXPLORACION);
    if (nombre_con_cinematica) //la cinematica encima del mapa
    {
        pila_push(&pila, ESTADO_CINEMATICA);
        cinematica_empezar(0);
    }
}

void actualizar_nombre(void)
{
    //El frame pasado se dibujo "Conectando...", ahora si se llama al puente (tarda un poco)
    if (conectando)
    {
        conectando = 0;
        if (cuenta_entrar(nombre_jugador, clave_jugador))
        {
            empezar_partida();
        }
        else
        {
            snprintf(error_nombre, sizeof(error_nombre), "%s", cuenta_mensaje());
        }
        return;
    }

    int c = GetCharPressed(); //regresa las teclas escritas en este frame, una por una
    while (c > 0)
    {
        error_nombre[0] = '\0'; //al volver a escribir se quita el error
        if (campo_nombre == 0)
        {
            if (c == ' ') c = '_';
            int valido = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
            if (valido && largo_nombre < MAX_NOMBRE_JUGADOR)
            {
                nombre_jugador[largo_nombre++] = (char)c;
                nombre_jugador[largo_nombre] = '\0';
            }
        }
        else if (c > 32 && c < 127 && largo_clave < (int)sizeof(clave_jugador) - 1)
        {
            clave_jugador[largo_clave++] = (char)c;
            clave_jugador[largo_clave] = '\0';
        }
        c = GetCharPressed();
    }

    if (IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE))
    {
        if (campo_nombre == 0 && largo_nombre > 0) nombre_jugador[--largo_nombre] = '\0';
        if (campo_nombre == 1 && largo_clave > 0) clave_jugador[--largo_clave] = '\0';
    }

    if ((IsKeyPressed(KEY_TAB) || IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_UP)) && hay_puente)
    {
        campo_nombre = 1 - campo_nombre;
    }

    if (IsKeyPressed(KEY_ESCAPE))
    {
        memset(clave_jugador, 0, sizeof(clave_jugador));
        largo_clave = 0;
        pila_pop(&pila); //regresa al menu
        return;
    }

    //Enter: sin contrasena = invitado, con contrasena = se revisa con el puente
    if (IsKeyPressed(KEY_ENTER) && largo_nombre >= MIN_NOMBRE_JUGADOR)
    {
        error_nombre[0] = '\0';
        if (largo_clave == 0) empezar_partida();
        else conectando = 1;
    }
}

void dibujar_campo(Rectangle caja, const char *etiqueta, const char *texto, int activo)
{
    texto_dibujar(etiqueta, (int)caja.x, (int)caja.y - 30, 24, activo ? RAYWHITE : GRAY);
    DrawRectangleRec(caja, (Color){20, 12, 28, 255});
    DrawRectangleLinesEx(caja, 3, activo ? PINK : DARKGRAY);
    texto_dibujar(texto, (int)caja.x + 20, (int)caja.y + 14, 34, RAYWHITE); //34 para que salga en MedievalSharp (se ven mayusculas y minusculas)
    if (activo && ((int)(GetTime() * 2)) % 2 == 0) //cursor que parpadea
    {
        texto_dibujar("_", (int)caja.x + 24 + texto_medir(texto, 34), (int)caja.y + 14, 34, PINK);
    }
}

void dibujar_nombre(void)
{
    DrawRectangle(0, 0, ANCHO_VENTANA, ALTO_VENTANA, (Color){35, 20, 45, 255});
    const char *titulo = "Como te llamas, heroe?";
    texto_dibujar(titulo, ANCHO_VENTANA / 2 - texto_medir(titulo, 44) / 2, 130, 44, RAYWHITE);

    Rectangle caja_usuario = {ANCHO_VENTANA / 2.0f - 260, 250, 520, 64};
    dibujar_campo(caja_usuario, "Usuario", nombre_jugador, campo_nombre == 0);
    texto_dibujar(TextFormat("%d / %d", largo_nombre, MAX_NOMBRE_JUGADOR), (int)(caja_usuario.x + caja_usuario.width) - 70, (int)(caja_usuario.y + caja_usuario.height) + 8, 18, GRAY);

    //La contrasena se ve como asteriscos
    if (hay_puente)
    {
        char asteriscos[64];
        for (int i = 0; i < largo_clave; i++) asteriscos[i] = '*';
        asteriscos[largo_clave] = '\0';
        Rectangle caja_clave = {ANCHO_VENTANA / 2.0f - 260, 380, 520, 64};
        dibujar_campo(caja_clave, "Contrasena (vacia = invitado)", asteriscos, campo_nombre == 1);
    }
    else
    {
        const char *aviso = "Sin puente.txt: solo se puede jugar como invitado";
        texto_dibujar(aviso, ANCHO_VENTANA / 2 - texto_medir(aviso, 22) / 2, 400, 22, GRAY);
    }

    const char *ayuda;
    if (largo_nombre < MIN_NOMBRE_JUGADOR) ayuda = "Minimo 3 letras (letras, numeros y _)";
    else if (largo_clave > 0) ayuda = "Enter: entrar con tu cuenta   Tab: cambiar campo   Esc: regresar";
    else ayuda = hay_puente ? "Enter: jugar como invitado   Tab: cambiar campo   Esc: regresar" : "Enter: jugar como invitado   Esc: regresar";
    texto_dibujar(ayuda, ANCHO_VENTANA / 2 - texto_medir(ayuda, 22) / 2, 500, 22, GRAY);

    if (error_nombre[0] != '\0') texto_dibujar(error_nombre, ANCHO_VENTANA / 2 - texto_medir(error_nombre, 22) / 2, 540, 22, RED);
    if (conectando)
    {
        const char *texto = "Conectando...";
        texto_dibujar(texto, ANCHO_VENTANA / 2 - texto_medir(texto, 30) / 2, 580, 30, GOLD);
    }
}
