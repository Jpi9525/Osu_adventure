/*
    Este archivo implementa una pila de estados del juego, hecha con una lista enlazada
    con el fin de que el juego pueda tener varios estados a la vez, y el que se dibuja 
    y se actualiza es el que esta en el TOPE de la pila

    El estado que esta en el TOPE de la pila es el que se actualiza y se dibuja.
    Ejemplo:  Menu -> (Jugar) -> Exploracion -> (P) -> Pausa

    push(MENU), push(EXPLORACION), push(PAUSA)

    Al quitar la pausa con pop(), se regresa solo a EXPLORACION.
*/

#ifndef PILA_ESTADOS_H
#define PILA_ESTADOS_H

//Todos los estados posibles del juego 
typedef enum Estado
{
    ESTADO_MENU,
    ESTADO_CINEMATICA,
    ESTADO_EXPLORACION,
    ESTADO_PAUSA,
    ESTADO_COMBATE,
    ESTADO_TUTORIAL,
    ESTADO_RESULTADO,
    ESTADO_NOMBRE, //escribir el nombre del jugador antes de empezar
    ESTADO_LIBRE //modo libre: lista de canciones, cancion y resultado (libre.c)
} Estado;

//Cada nodo guarda un estado y apunta al nodo que esta debajo
typedef struct NodoEstado
{
    Estado estado;
    struct NodoEstado *abajo;
} NodoEstado;

typedef struct PilaEstados
{
    NodoEstado *tope; //el ultimo que entro (el estado actual)
    int tam; //cuantos estados hay
} PilaEstados;

void pila_iniciar(PilaEstados *pila);
void pila_push(PilaEstados *pila, Estado estado); //mete un estado arriba
void pila_pop(PilaEstados *pila); //quita el de arriba
Estado pila_tope(const PilaEstados *pila); //consulta el de arriba
Estado pila_debajo(const PilaEstados *pila); //consulta el que esta justo debajo del tope
int pila_vacia(const PilaEstados *pila);
void pila_vaciar(PilaEstados *pila);  //libera toda la memoria

#endif
