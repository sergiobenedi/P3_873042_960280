/*********************************************************************************************
* Fichero:	tp.c
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:	Pantalla tactil: lectura por ADC, antirrebotes y calibracion de 5 puntos
* Version:	3.0
*********************************************************************************************/

/*--- ficheros de cabecera ---*/
#include "tp.h"
#include "lcd.h"
#include "cola.h"
#include "eventos.h"
#include "44blib.h"
#include "44b.h"
#include <stdlib.h>

/*--- constantes ---*/
/* Calibracion: lo minimo que debe separar las lecturas de los dos bordes de un eje (la placa da
 * unas 500 cuentas de recorrido) y lo que se admite que el centro se aleje de su cruz (px) */
#define TP_SALTO_MIN	100
#define TP_TOLERANCIA	12

/* Puerto E: PE4..PE7 manejan las placas del tactil (TSPX, TSPY, TSMY, TSMX) y son salidas desde
 * Port_Init. PE0..PE3 no son nuestros: solo se toca el nibble alto, nunca el registro entero.
 * Valores del fabricante: reposo (0xb8, esperando el toque), medir X (0x68) y medir Y (0x98) */
#define PE_TS		0xF0
#define PE_REPOSO	0xB0
#define PE_MEDIR_X	0x60
#define PE_MEDIR_Y	0x90

/* EINT2 = pin 2 del puerto G: a 0 mientras se toca (con PE_REPOSO) */
#define PG_EINT2	(1 << 2)

/* ADCCON: bit 0 lanza la conversion y se borra solo, bit 6 (ECFLG) avisa de que ha acabado,
 * bits 4:2 eligen el canal (X = AIN1, Y = AIN0). ADCDAT trae 10 bits */
#define ADC_START	(1 << 0)
#define ADC_ECFLG	(1 << 6)
#define ADC_CANAL_X	(1 << 2)
#define ADC_CANAL_Y	(0 << 2)
#define ADC_DATO	0x3FF

#define MUESTRAS	5		// lecturas que se promedian en cada eje
#define MAX_ESPERAS	10		// tics esperando una conversion antes de darla por perdida

/* Tiempos (ms). PROVISIONALES: se miden en la placa (8.6), como se hizo con los botones */
#define TIC_MS		1		// entre pasos de una medida: asienta las placas y deja acabar al ADC
#define TRP_MS		20		// rebote al tocar: hasta aqui el toque no cuenta
#define ENCUESTA_MS	20		// periodo con que se mira si se ha soltado
#define TRD_MS		50		// rebote al soltar: EINT2 sigue enmascarada

/* Timer4, solo del tactil. Timers 4-5 tienen su propio preescalado, asi que no se tocan los demas:
 * preescalado 255 y divisor 1/2 -> 125 kHz = 125 cuentas por ms (como el timer0), maximo 524 ms */
#define CUENTAS_POR_MS	125
#define T4_START		(1 << 20)
#define T4_MANUAL_UPD	(1 << 21)
#define T4_INVERTER		(1 << 22)
#define T4_AUTO_RELOAD	(1 << 23)
#define T4_BITS			(T4_START | T4_MANUAL_UPD | T4_INVERTER | T4_AUTO_RELOAD)

/*--- variables del modulo ---*/
/* Solo las tocan las RSI de EINT2 y del timer4 (que no se anidan): nadie mas */
enum { ESPERANDO, RETARDO_TRP, MEDIR_X, MEDIR_Y, CONFIRMAR, ENCUESTA, RETARDO_TRD };
static volatile int estado = ESPERANDO;
static int muestras;			// lecturas ya sumadas del eje que se mide
static int convirtiendo;		// hay una conversion lanzada y sin recoger
static int esperas;				// tics que lleva esperando esa conversion
static unsigned int suma;
static unsigned int x_crudo, y_crudo;
static volatile unsigned int fallos;	// conversiones perdidas (para mirar con gdb)

/* Calibracion: la escribe el programa principal y la lee la RSI del timer4. Se escribe todo antes de
 * poner calibrado a 1, que es lo ultimo */
static int cal_siguiente = 0;		// toque que se espera durante la calibracion (0..TP_PUNTOS * TP_TOQUES - 1)
static int cal_suma[TP_PUNTOS][2];	// suma de las lecturas crudas (x, y) de los toques de cada punto
static int cal_raw[TP_PUNTOS][2];	// lecturas crudas (x, y) de cada punto: el promedio de sus toques
static int cal_x0, cal_x1;			// lectura cruda de X en el borde izquierdo y en el derecho de las cruces
static int cal_y0, cal_y1;			// lo mismo de Y arriba y abajo
static volatile int calibrado = 0;	// 1: EV_TOQUE trae pixeles
static int cal_error = -1;			// px que se alejo el centro en la ultima calibracion; -1 si no se llego a medir

static void Eint2_ISR(void) __attribute__((interrupt("IRQ")));
static void Timer4_ISR(void) __attribute__((interrupt("IRQ")));

/*--- calibracion ---*/
/* Recta que pasa por (r0 -> p0) y (r1 -> p1), recortada a 0..max. Vale con el eje invertido (r1 < r0).
 * Un entero por eje: no hay float en el ARM7 */
static int ajustar(int r, int r0, int r1, int p0, int p1, int max)
{
	int p = p0 + (r - r0) * (p1 - p0) / (r1 - r0);

	return (p < 0) ? 0 : ((p > max) ? max : p);
}

/* Lectura cruda -> pixel. Solo con la calibracion hecha (cal_x0 != cal_x1 y cal_y0 != cal_y1) */
static void convertir(int rx, int ry, int *x, int *y)
{
	int x0, y0, x1, y1;

	tp_calibrar_pos(0, &x0, &y0);		// arriba izquierda
	tp_calibrar_pos(3, &x1, &y1);		// abajo derecha
	*x = ajustar(rx, cal_x0, cal_x1, x0, x1, LCD_XSIZE - 1);
	*y = ajustar(ry, cal_y0, cal_y1, y0, y1, LCD_YSIZE - 1);
}

/*--- maquina de estados ---*/
/* Un solo disparo: avisa a tp_tic() al vencer */
static void programar(unsigned int ms)
{
	rTCNTB4 = ms * CUENTAS_POR_MS;
	rTCON = (rTCON & ~T4_BITS) | T4_MANUAL_UPD;		// carga TCNTB4 en el contador
	rTCON = (rTCON & ~T4_BITS) | T4_START;			// arranca sin auto-reload
}

static void puerto_e(unsigned int valor)
{
	rPDATE = (rPDATE & ~PE_TS) | valor;
}

static int tocando(void)
{
	return !(rPDATG & PG_EINT2);
}

/* Pone las placas y el canal del eje y deja un tic para que se asienten antes de convertir */
static void empezar_eje(int eje)
{
	puerto_e(eje == MEDIR_X ? PE_MEDIR_X : PE_MEDIR_Y);
	rADCCON = (eje == MEDIR_X) ? ADC_CANAL_X : ADC_CANAL_Y;
	muestras = 0;
	suma = 0;
	convirtiendo = 0;
	esperas = 0;
	estado = eje;
	programar(TIC_MS);
}

static void reposo(void)
{
	puerto_e(PE_REPOSO);
	estado = RETARDO_TRD;
	programar(TRD_MS);
}

/* Un paso de la medida: lanza una conversion o recoge la del tic anterior. Nunca espera dentro */
static void medir(void)
{
	if (convirtiendo)
	{
		if ((rADCCON & (ADC_START | ADC_ECFLG)) != ADC_ECFLG)	// aun no ha acabado
		{
			if (++esperas > MAX_ESPERAS)		// no acaba nunca: se abandona el toque
			{
				fallos++;
				reposo();
			}
			else
				programar(TIC_MS);
			return;
		}
		suma += rADCDAT & ADC_DATO;
		convirtiendo = 0;
		if (++muestras == MUESTRAS)
		{
			if (estado == MEDIR_X)
			{
				x_crudo = suma / MUESTRAS;
				empezar_eje(MEDIR_Y);
			}
			else
			{
				y_crudo = suma / MUESTRAS;
				puerto_e(PE_REPOSO);			// un tic para que la linea de EINT2 se asiente
				estado = CONFIRMAR;
				programar(TIC_MS);
			}
			return;
		}
	}
	rADCCON |= ADC_START;
	convirtiendo = 1;
	esperas = 0;
	programar(TIC_MS);
}

/* La llama la RSI del timer4 cada vez que vence un retardo */
static void tp_tic(void)
{
	switch (estado)
	{
	case RETARDO_TRP:
		if (tocando())					// toque confirmado tras el rebote: se mide
			empezar_eje(MEDIR_X);
		else							// pulso espurio: sin aviso
			reposo();
		break;

	case MEDIR_X:
	case MEDIR_Y:
		medir();
		break;

	case CONFIRMAR:
		if (tocando())					// sigue ahi tras medir: la medida vale
		{
			int x = x_crudo, y = y_crudo;

			if (calibrado)
				convertir(x_crudo, y_crudo, &x, &y);
			cola_encolar(EV_TOQUE, TP_DATO(x, y));
			estado = ENCUESTA;
			programar(ENCUESTA_MS);
		}
		else							// se levanto a mitad de la medida: se descarta
			reposo();
		break;

	case ENCUESTA:
		if (tocando())
			programar(ENCUESTA_MS);
		else
		{
			estado = RETARDO_TRD;
			programar(TRD_MS);
		}
		break;

	case RETARDO_TRD:					// reactivar el tactil
		estado = ESPERANDO;
		rI_ISPC = BIT_EINT2;			// primero borrar los rebotes y los flancos de las medidas...
		rINTMSK &= ~BIT_EINT2;			// ...y solo despues desenmascarar
		break;

	default:							// ESPERANDO: aviso que no esperabamos
		break;
	}
}

/*--- rutinas de servicio de interrupcion ---*/
/* Solo hay IRQ en ESPERANDO: en los demas estados la linea esta enmascarada */
static void Eint2_ISR(void)
{
	rINTMSK |= BIT_EINT2;				// los rebotes ya no interrumpen
	estado = RETARDO_TRP;
	programar(TRP_MS);
	rI_ISPC = BIT_EINT2;
}

static void Timer4_ISR(void)
{
	tp_tic();
	rI_ISPC = BIT_TIMER4;
}

/*--- funciones visibles ---*/
/* INTMOD, INTCON y CLKCON no se tocan (el fabricante los pisaba). Si el ADC no diera lecturas
 * en la placa (fallos > 0 con gdb), mirar el bit del ADC de CLKCON */
void tp_init(void)
{
	/* Timer4 parado hasta que el primer toque lo programe */
	pISR_TIMER4 = (unsigned) Timer4_ISR;
	rTCFG0 = (rTCFG0 & ~(0xFF << 16)) | (255 << 16);	// preescalado timers 4-5 = 255 (bits 23:16)
	rTCFG1 &= ~(0xF << 16);								// divisor timer4 = 1/2 (bits 19:16 = 0000)
	rTCMPB4 = 0;
	rTCON &= ~T4_BITS;
	rI_ISPC = BIT_TIMER4;
	rINTMSK &= ~BIT_TIMER4;

	rPCONG |= 0x30;										// pin 2 (bits 5:4) = 11 -> EINT2
	rPUPG  &= ~PG_EINT2;								// pull-up activado (0 = activo)
	rEXTINT = (rEXTINT & ~0x700) | 0x200;				// EINT2 (bits 10:8) por flanco de bajada (010)
	puerto_e(PE_REPOSO);
	rADCPSR = 1;										// preescalado del ADC (valor del fabricante)

	pISR_EINT2 = (unsigned) Eint2_ISR;
	Delay(10);											// 1 ms: que la linea se asiente tras poner el reposo
	rI_ISPC = BIT_EINT2;								// borra el flanco que haya podido salir al configurar
	rINTMSK &= ~BIT_EINT2;
}

void tp_calibrar_pos(int i, int *x, int *y)
{
	/* 0 = arriba izq, 1 = arriba der, 2 = abajo izq, 3 = abajo der, 4 = centro */
	*x = (i == 4) ? LCD_XSIZE / 2 : ((i & 1) ? LCD_XSIZE - 1 - TP_MARGEN : TP_MARGEN);
	*y = (i == 4) ? LCD_YSIZE / 2 : ((i & 2) ? LCD_YSIZE - 1 - TP_MARGEN : TP_MARGEN);
}

int tp_calibrado(void)
{
	return calibrado;
}

void tp_calibrar_inicio(void)
{
	calibrado = 0;
	cal_siguiente = 0;
}

/* Con los 4 puntos de las esquinas se saca la lectura de cada borde (promedio de las dos esquinas de
 * ese lado) y el centro comprueba la recta */
int tp_calibrar_punto(uint32_t dato)
{
	int xc, yc, cx, cy, p = cal_siguiente / TP_TOQUES;

	if (cal_siguiente % TP_TOQUES == 0)
		cal_suma[p][0] = cal_suma[p][1] = 0;
	cal_suma[p][0] += TP_X(dato);
	cal_suma[p][1] += TP_Y(dato);
	if (++cal_siguiente < TP_PUNTOS * TP_TOQUES)
		return TP_CAL_FALTAN;
	cal_siguiente = 0;					// si falla, se repite desde el primer toque
	for (p = 0; p < TP_PUNTOS; p++)
	{
		cal_raw[p][0] = cal_suma[p][0] / TP_TOQUES;
		cal_raw[p][1] = cal_suma[p][1] / TP_TOQUES;
	}

	cal_x0 = (cal_raw[0][0] + cal_raw[2][0]) / 2;		// izquierda
	cal_x1 = (cal_raw[1][0] + cal_raw[3][0]) / 2;		// derecha
	cal_y0 = (cal_raw[0][1] + cal_raw[1][1]) / 2;		// arriba
	cal_y1 = (cal_raw[2][1] + cal_raw[3][1]) / 2;		// abajo
	cal_error = -1;
	if (abs(cal_x1 - cal_x0) < TP_SALTO_MIN || abs(cal_y1 - cal_y0) < TP_SALTO_MIN)
		return TP_CAL_MAL;				// no se ha tocado donde tocaba (o ejes cambiados)

	convertir(cal_raw[4][0], cal_raw[4][1], &xc, &yc);
	tp_calibrar_pos(4, &cx, &cy);
	cal_error = (abs(xc - cx) > abs(yc - cy)) ? abs(xc - cx) : abs(yc - cy);
	if (cal_error > TP_TOLERANCIA)
		return TP_CAL_MAL;

	calibrado = 1;
	return TP_CAL_OK;
}

int tp_calibrar_error(void)
{
	return cal_error;
}
