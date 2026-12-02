/*********************************************************************************************
* Fichero:		entrada.h
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:		maquina de estados de la entrada de jugada (INICIO, FILA, COLUMNA, CONFIRMAR)
* Version:	3.0
*********************************************************************************************/

#ifndef _ENTRADA_H_
#define _ENTRADA_H_

#include "button.h"

/* P3: todas las llama el programa principal (pantalla.c), nunca una RSI. Las RSI encolan eventos
 * (cola.h) y pantalla.c los reparte aqui */

/*--- un evento por funcion ---*/
void entrada_boton_pulsado(int boton);	// pulsacion confirmada (BOTON_IZQ / BOTON_DER)
void entrada_boton_soltado(int boton);	// el boton se ha soltado
void entrada_tecla(int tecla);			// tecla del teclado matricial confirmada (1-8, TECLA_OK, TECLA_NO)
void entrada_temporizador(void);		// ha vencido el temporizador de la entrada (ver timer.h)

/*--- tactil: lo que el toque pide a la maquina ---*/
/* Propone la casilla (0-7, 0-7) como jugada: si vale empieza el parpadeo y devuelve 1; si esta
 * ocupada o no voltea, vuelve a pedir la fila y devuelve 0. Solo se acepta esperando fila o columna */
int entrada_proponer(int fila, int columna);

/* Cancela la jugada si esta parpadeando y devuelve 1; si no, no hace nada y devuelve 0 */
int entrada_cancelar(void);

/*--- control y consulta ---*/
void entrada_inicializar(void);			// 8led apagado y maquina en INICIO (despues de D8Led_init)
void entrada_empezar(void);				// INICIO -> pide la fila (8led = F): empieza la partida

/* Lo que el LCD tiene que resaltar. Devuelve uno de estos valores y deja la seleccion en fila y
 * columna (0-7; -1 si aun no hay):
 *   SEL_NADA: nada. SEL_FILA: la fila. SEL_CASILLA: la casilla (fila, columna).
 *   SEL_FICHA_ON / SEL_FICHA_OFF: confirmando (fila, columna), fase del parpadeo de la ficha */
enum { SEL_NADA, SEL_FILA, SEL_CASILLA, SEL_FICHA_ON, SEL_FICHA_OFF };
int entrada_seleccion(int *fila, int *columna);

/* Si hay una jugada confirmada, la devuelve en fila y columna (indices 0-7), la consume y
 * devuelve 1. Si no, devuelve 0 */
int entrada_jugada_lista(int *fila, int *columna);

#endif /* _ENTRADA_H_ */
