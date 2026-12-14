/*********************************************************************************************
* Fichero:		tp.h
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:		pantalla tactil: lectura por ADC, antirrebotes y calibracion de 5 puntos
* Version:	3.0
*********************************************************************************************/

#ifndef _TP_H_
#define _TP_H_

#include <stdint.h>

/*--- constantes ---*/
/* El dato de EV_TOQUE lleva x en los 16 bits altos e y en los bajos. Con la pantalla calibrada son
 * pixeles (x 0..319, y 0..239). Mientras se calibra son las lecturas crudas del ADC (10 bits) */
#define TP_DATO(x, y)	((((uint32_t)(x)) << 16) | ((uint32_t)(y) & 0xffff))
#define TP_X(dato)		((int)((dato) >> 16))
#define TP_Y(dato)		((int)((dato) & 0xffff))

/* Calibracion: 4 esquinas y el centro, en este orden. Las cruces se dibujan a TP_MARGEN de los bordes */
#define TP_PUNTOS		5
#define TP_MARGEN		20

/* Toques por cruz: se promedian (un solo toque cae a 5-8 px de donde luego se toca con cuidado).
 * La calibracion pide TP_PUNTOS * TP_TOQUES toques, de TP_TOQUES en TP_TOQUES por cruz */
#define TP_TOQUES		2

/* Resultado de tp_calibrar_punto */
enum { TP_CAL_FALTAN, TP_CAL_OK, TP_CAL_MAL };

/*--- declaracion de funciones visibles del modulo tp.c/tp.h ---*/
/* Inicializa el tactil y desenmascara EINT2. Despues de Lcd_Init (comparten el puerto E) */
void tp_init(void);

/* Posicion en pantalla de la cruz del punto i (0..TP_PUNTOS - 1), para que la dibuje quien calibra */
void tp_calibrar_pos(int i, int *x, int *y);

/* Empieza una calibracion: hasta que acabe, EV_TOQUE trae lecturas crudas, no pixeles */
void tp_calibrar_inicio(void);

/* 1 si hay calibracion valida (EV_TOQUE trae pixeles); 0 si no se ha hecho, se esta rehaciendo o se omitio */
int tp_calibrado(void);

/* Da el dato crudo de un EV_TOQUE como el siguiente toque (TP_TOQUES por cruz). TP_CAL_FALTAN:
 * pedir el siguiente. Al llegar al ultimo calcula: TP_CAL_OK (ya hay pixeles) o TP_CAL_MAL (el
 * centro no cuadra: hay que repetir desde el primer toque) */
int tp_calibrar_punto(uint32_t dato);

/* Lo que se alejo el centro de su cruz (px) en la ultima calibracion completa; -1 si ni se llego a
 * medir (esquinas demasiado juntas). Sirve para decidir si TP_TOLERANCIA es muy estricta */
int tp_calibrar_error(void);

#endif /* _TP_H_ */
