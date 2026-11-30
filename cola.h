/*********************************************************************************************
* Fichero:		cola.h
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:		cola de eventos de las RSI al programa principal
* Version:	1.0
*********************************************************************************************/

#ifndef _COLA_H_
#define _COLA_H_

#include <stdint.h>

/*--- constantes ---*/
#define TAM_COLA	32		// potencia de 2; caben TAM_COLA - 1 eventos sin atender

/*--- declaracion de funciones visibles del modulo cola.c/cola.h ---*/
/* Solo desde una RSI. Encola el evento (ids de eventos.h) con su dato y lo apila tambien en la pila
 * de depuracion. Si la cola esta llena el evento se descarta y se cuenta en cola_perdidos */
void cola_encolar(uint8_t id, uint32_t dato);

/* Solo desde el programa principal. Si hay evento lo saca en id y dato y devuelve 1; si no, 0 */
int cola_desencolar(uint8_t *id, uint32_t *dato);

#endif /* _COLA_H_ */
