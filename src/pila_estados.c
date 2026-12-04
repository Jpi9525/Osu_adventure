/*
    Implementacion de la pila de estados con memoria dinamica (malloc / free).
*/

#include <stdlib.h>
#include "pila_estados.h"

//Inicializa la pila vacia
void pila_iniciar(PilaEstados *pila)
{
    pila->tope = NULL;
    pila->tam = 0;
}

//Crea un nodo nuevo y lo pone ARRIBA de la pila
void pila_push(PilaEstados *pila, Estado estado)
{
    NodoEstado *nuevo = (NodoEstado *)malloc(sizeof(NodoEstado));
    if (nuevo == NULL) return; //no hubo memoria

    nuevo->estado = estado;
    nuevo->abajo = pila->tope; //el que era el tope queda debajo
    pila->tope = nuevo; //el nuevo es el tope
    pila->tam++;
}

//Quita el nodo de arriba y libera su memoria
void pila_pop(PilaEstados *pila)
{
    if (pila->tope == NULL) return; //pila vacia: no hay nada que quitar

    NodoEstado *viejo = pila->tope;
    pila->tope = viejo->abajo; //el de abajo pasa a ser el tope
    free(viejo);
    pila->tam--;
}

//Devuelve el estado actual (si la pila esta vacia, el menu)
Estado pila_tope(const PilaEstados *pila)
{
    if (pila->tope == NULL) return ESTADO_MENU;
    return pila->tope->estado;
}

//Devuelve el estado que esta justo debajo del tope (sin quitar nada).
//Sirve para la pausa: dibujamos lo que estaba debajo (congelado) y encima el aviso de pausa.
Estado pila_debajo(const PilaEstados *pila)
{
    //Si no hay tope o el tope no tiene nada debajo, regresamos el menu
    if (pila->tope == NULL || pila->tope->abajo == NULL)
    {
        return ESTADO_MENU;
    }
    return pila->tope->abajo->estado; //el estado del nodo de abajo del tope
}

int pila_vacia(const PilaEstados *pila)
{
    return pila->tope == NULL;
}

//Hace pop hasta que no quede nada (para no dejar memoria sin liberar)
void pila_vaciar(PilaEstados *pila)
{
    while (!pila_vacia(pila))
    {
        pila_pop(pila);
    }
}
