#include "juego.h"

//Variables que usan varios archivos
PilaEstados pila; //en que estado esta el juego
int salir = 0; //1 = termina el ciclo principal

//El heroe y los niveles 
Heroe heroe;
Nivel *primer_nivel = NULL;
Nivel *nivel_actual = NULL;
const Vector3 DISTANCIA_CAMARA = {10.0f, 10.0f, 10.0f}; //distancia fija de la camara al heroe
int juego_terminado = 0; //1 = vencio al ultimo enemigo y vio la cinematica final
int cinematica_final = 0; //1 = la cinematica que se esta viendo es la del final

//Las caras 
Rostro mascara_heroe;
Rostro cara_brujo;

//El combate
Ritmo ritmo;

//Tutorial 
int pantalla_tutorial = 0;
float tiempo_tutorial = 0.0f;
Enemigo *enemigo_tutorial = NULL;
int tutorial_visto = 0;

//Pantalla de resultado
int resultado_gano = 0;
int resultado_con_puntos = 0;
const char *resultado_enemigo = NULL;
float tiempo_resultado = 0.0f;

//Jugador, cronometro y la partida guardada
char nombre_jugador[MAX_NOMBRE_JUGADOR + 1] = "";
float tiempo_partida = 0.0f; //segundos jugados (mapa y combate)
float tiempo_nivel = 0.0f; //segundos en el nivel actual
const char *archivo_partida = NULL; //ruta del JSON guardado (para mostrarla en el resultado)
char mensaje_subida[256] = ""; //si la partida se subio a la cuenta o no


//La cinematica
void actualizar_cinematica(float dt)
{
    if (cinematica_actualizar(dt))
    {
        pila_pop(&pila);
        if (cinematica_final)
        {
            cinematica_final = 0;
            juego_terminado = 1;
        }
    }
}


//Dibuja segun el estado del tope de la pila
void dibujar_estado(Estado estado)
{
    switch (estado)
    {
        case ESTADO_MENU: dibujar_menu(); break;
        case ESTADO_CINEMATICA: cinematica_dibujar(); break;
        case ESTADO_LIBRE: libre_dibujar(); break;
        case ESTADO_EXPLORACION: dibujar_exploracion(); break;
        case ESTADO_COMBATE: dibujar_combate(); break;
        case ESTADO_TUTORIAL: dibujar_tutorial(); break;
        case ESTADO_RESULTADO: dibujar_resultado(); break;
        case ESTADO_NOMBRE: dibujar_nombre(); break;
        case ESTADO_PAUSA: dibujar_estado(pila_debajo(&pila));
            dibujar_pausa();
            break;
    }
}


//Main
int main(void)
{
    //La ventana, audio y carpeta del proyecto
    InitWindow(ANCHO_VENTANA, ALTO_VENTANA, "Osu Adventure");

    SetTargetFPS(60);

    InitAudioDevice();

    ChangeDirectory(GetApplicationDirectory());
    ChangeDirectory("..");

    //El rostro, caballero y texturas 
    rostro_iniciar_grafo();
    rostro_imprimir_resumen();
    rostro_crear(&mascara_heroe, 1);
    rostro_crear(&cara_brujo, 0); //la cara del brujo
    caballero_cargar();
    cinematica_cargar(&mascara_heroe, &cara_brujo);
    texto_cargar();
    cargar_texturas_mapa();

    //Las luces del mapa
    luz_poner_ambiente(LUZ_AMBIENTE);
    luz_poner_sol(SOL_DIRECCION, SOL_COLOR, SOL_INTENSIDAD);
    luz_poner_camara(DISTANCIA_CAMARA);

    //Los niveles
    primer_nivel = niveles_cargar(LISTA_NIVELES);
    printf("Niveles en la lista: %d\n", niveles_contar(primer_nivel));

    SetExitKey(KEY_NULL); //ESC ya no cierra el juego

    reiniciar_mundo();

    //El juego empieza en el menu
    pila_iniciar(&pila);
    pila_push(&pila, ESTADO_MENU);

    //El ciclo principal (actualizar y dibujar segun el estado de la pila)
    while (!WindowShouldClose() && !salir)
    {
        float dt = GetFrameTime();

        switch (pila_tope(&pila))
        {
            case ESTADO_MENU: actualizar_menu(); break;
            case ESTADO_CINEMATICA: actualizar_cinematica(dt); break;
            case ESTADO_LIBRE: if (libre_actualizar(dt)) pila_pop(&pila); break;
            case ESTADO_EXPLORACION: actualizar_exploracion(dt); break;
            case ESTADO_PAUSA: actualizar_pausa(); break;
            case ESTADO_COMBATE: actualizar_combate(dt); break;
            case ESTADO_TUTORIAL: actualizar_tutorial(dt); break;
            case ESTADO_RESULTADO: actualizar_resultado(dt); break;
            case ESTADO_NOMBRE: actualizar_nombre(); break;
            default: break;
        }

        BeginDrawing();

            ClearBackground((Color){30, 30, 40, 255});

            dibujar_estado(pila_tope(&pila));

            DrawFPS(ANCHO_VENTANA - 90, 10);

        EndDrawing();
    }

    //Liberar todo
    pila_vaciar(&pila);
    detener_musica();
    rostro_destruir(&mascara_heroe);
    rostro_destruir(&cara_brujo);
    partituras_liberar();
    caballero_descargar();
    cinematica_descargar();
    texto_descargar();
    libre_terminar();
    descargar_texturas_mapa();
    niveles_liberar(primer_nivel);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
