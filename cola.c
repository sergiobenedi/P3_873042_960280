/*********************************************************************************************
* Fichero:		cola.c
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:		cola de eventos de las RSI al programa principal
* Version:	3.0
*********************************************************************************************/

/*--- ficheros de cabecera ---*/
#include "cola.h"
#include "lista.h"
#include "timer2.h"

/*--- variables globales del modulo ---*/
/* Cola circular de un productor (las RSI, que no se anidan) y un consumidor (el programa principal):
 * escribir solo lo cambian las RSI y leer solo el programa principal, asi no hace falta exclusion
 * mutua. Vacia cuando leer == escribir; llena cuando escribir + 1 == leer */
static volatile uint8_t ids[TAM_COLA];
static volatile uint32_t datos[TAM_COLA];
static volatile unsigned int escribir = 0;
static volatile unsigned int leer = 0;
static volatile unsigned int cola_perdidos = 0;	// eventos descartados por cola llena (ver en el depurador)

/*--- codigo de las funciones ---*/
void cola_encolar(uint8_t id, uint32_t dato)
{
	unsigned int siguiente = (escribir + 1) % TAM_COLA;

	guardar_eventos(id, timer2_leer());
	if (siguiente == leer)
	{
		cola_perdidos++;
		return;
	}
	ids[escribir] = id;
	datos[escribir] = dato;
	escribir = siguiente;		// lo ultimo: hasta aqui el programa principal no ve el evento
}

int cola_desencolar(uint8_t *id, uint32_t *dato)
{
	if (leer == escribir)
		return 0;
	*id = ids[leer];
	*dato = datos[leer];
	leer = (leer + 1) % TAM_COLA;	// lo ultimo: libera el hueco para las RSI
	return 1;
}
