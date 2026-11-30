/*********************************************************************************************
* Fichero:		reversi8_2026.h
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:		interfaz del juego Reversi de 8 casillas
* Version:	3.0
*********************************************************************************************/

#ifndef _REVERSI8_2026_H_
#define _REVERSI8_2026_H_

/* Valores de las casillas (definidos en reversi8_2026.c) */
extern const char CASILLA_VACIA;
extern const char FICHA_BLANCA;		// maquina
extern const char FICHA_NEGRA;		// humano

/* Juega una partida completa (llamada desde main). Pide cada jugada a pantalla_esperar_jugada */
void reversi8(void);

/* P3: consultas sobre la partida en curso (o la ultima jugada) */
char reversi8_casilla(int fila, int columna);		// CASILLA_VACIA, FICHA_BLANCA o FICHA_NEGRA
int reversi8_jugada_valida(int fila, int columna);	// 1 si las negras pueden poner ahi (vacia y voltea)

#endif /* _REVERSI8_2026_H_ */
