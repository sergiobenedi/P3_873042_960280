/*********************************************************************************************
* Fichero:	test_tp.c
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:	Prueba en el PC de la calibracion de tp.c (sin placa): simula una placa tactil con
*			recta propia, un eje invertido y ruido, y comprueba aciertos y rechazos.
* Uso:		gcc -Icommon -I. -o scripts/test_tp scripts/test_tp.c && scripts/test_tp
* Version:	1.0
*********************************************************************************************/

#include <assert.h>
#include <stdio.h>
#include <stdint.h>

#define __attribute__(x)		/* las RSI son del ARM: en el PC son funciones normales */
#include "../tp.c"

/* Lo que tp.c pide al resto del proyecto */
void Delay(int t) { (void)t; }
void cola_encolar(uint8_t id, uint32_t dato) { (void)id; (void)dato; }

static int ruido = 0;
static int r(int v) { ruido = (ruido + 1) % 5; return v + ruido - 2; }		// +-2 cuentas

/* Placa simulada: X crece con la pantalla, Y esta invertida */
static uint32_t toque(int sx, int sy)
{
	return TP_DATO(r(200 + sx * 17 / 10), r(900 - sy * 19 / 10));
}

static int calibrar(uint32_t (*lee)(int sx, int sy), int centro_en_esquina)
{
	int i, x, y, res = TP_CAL_FALTAN;

	tp_calibrar_inicio();
	for (i = 0; i < TP_PUNTOS * TP_TOQUES; i++)
	{
		tp_calibrar_pos(i / TP_TOQUES, &x, &y);
		if (i / TP_TOQUES == 4 && centro_en_esquina)
			tp_calibrar_pos(0, &x, &y);
		res = tp_calibrar_punto(lee(x, y));
	}
	return res;
}

static uint32_t ejes_cambiados(int sx, int sy) { return toque(sy, sx); }

int main(void)
{
	int x, y, sx, sy;

	/* bien calibrada: cualquier punto sale a menos de 4 px */
	assert(calibrar(toque, 0) == TP_CAL_OK);
	for (sx = 0; sx < LCD_XSIZE; sx += 20)
		for (sy = 0; sy < LCD_YSIZE; sy += 20)
		{
			convertir(TP_X(toque(sx, sy)), TP_Y(toque(sx, sy)), &x, &y);
			if (abs(x - sx) > 4 || abs(y - sy) > 4)		// ruido de +-2 cuentas, mas visible fuera de las cruces
			{
				printf("fallo: (%d,%d) sale como (%d,%d)\n", sx, sy, x, y);
				return 1;
			}
		}

	/* fuera de la pantalla se recorta, no se desborda */
	convertir(0, 0, &x, &y);			// Y esta invertida: cuenta 0 = abajo
	assert(x == 0 && y == LCD_YSIZE - 1);

	/* el centro no cuadra, o se tocaron los ejes cambiados: se rechaza y no queda calibrado */
	assert(calibrar(toque, 1) == TP_CAL_MAL && !calibrado);
	assert(calibrar(ejes_cambiados, 0) == TP_CAL_MAL && !calibrado);

	/* y se puede repetir despues de un fallo */
	assert(calibrar(toque, 0) == TP_CAL_OK && calibrado);

	puts("test_tp OK");
	return 0;
}
