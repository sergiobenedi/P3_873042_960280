/*********************************************************************************************
* Fichero:		pantalla.h
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:		interfaz del juego en el LCD: bucle de eventos, pantallas y repintado por DMA
* Version:	1.0
*********************************************************************************************/

#ifndef _PANTALLA_H_
#define _PANTALLA_H_

/*--- declaracion de funciones visibles del modulo pantalla.c/pantalla.h ---*/
/* Todas desde el programa principal. Mientras esperan atienden la cola de eventos y repintan */

void pantalla_inicializar(void);	// LCD (Lcd_Init) y buffers en blanco

/* Instrucciones y "Pulsa pantalla o boton"; vuelve con la partida empezada (tiempo a 0) */
void pantalla_inicio(void);

/* La llama reversi8 en cada turno del humano: muestra el tablero y espera a que se confirme una
 * jugada valida (botones o tactil). Devuelve la casilla (0-7) */
void pantalla_esperar_jugada(int *fila, int *columna);

/* Fin de partida: resultado sobre el tablero; vuelve con una partida nueva empezada */
void pantalla_fin(void);

#endif /* _PANTALLA_H_ */
