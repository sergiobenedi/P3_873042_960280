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

/* Puerto E: PE4..PE7 manejan las placas del tactil (TSPX, TSPY, TSMY, TSMX) y son salidas desde
 * Port_Init. PE0..PE3 no son nuestros: solo se toca el nibble alto, nunca el registro entero.
 * PE_REPOSO es el 0xb8 del fabricante (sin medir, esperando el toque) */
#define PE_TS		0xF0
#define PE_REPOSO	0xB0

/* EINT2 = pin 2 del puerto G */
#define PG_EINT2	(1 << 2)

/*--- variables del modulo ---*/
/* Solo las toca el programa principal (calibracion). 8.4 */
static int cal_siguiente = 0;		// punto que se espera durante la calibracion

static void Eint2_ISR(void) __attribute__((interrupt("IRQ")));

/* PROVISIONAL (8.2): solo para ver en placa que el toque interrumpe. Encola un toque sin
 * coordenadas y se enmascara, asi que el rebote no llena la cola. 8.3 lo sustituye por la maquina
 * de estados con timer, que lee X e Y, espera a que suelte y rearma EINT2 */
static void Eint2_ISR(void)
{
	rINTMSK |= BIT_EINT2;
	cola_encolar(EV_TOQUE, TP_DATO(0, 0));
	rI_ISPC = BIT_EINT2;
}

/* INTMOD, INTCON y CLKCON no se tocan (el fabricante los pisaba). Si el ADC no diera lecturas
 * en la placa, mirar el bit del ADC de CLKCON en el 8.3. El ADC se configura al medir (8.3) */
void tp_init(void)
{
	rPCONG |= 0x30;										// pin 2 (bits 5:4) = 11 -> EINT2
	rPUPG  &= ~PG_EINT2;								// pull-up activado (0 = activo)
	rEXTINT = (rEXTINT & ~0x700) | 0x200;				// EINT2 (bits 10:8) por flanco de bajada (010)
	rPDATE  = (rPDATE & ~PE_TS) | PE_REPOSO;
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

void tp_calibrar_inicio(void)
{
	cal_siguiente = 0;
}

/* 8.4: guardar la lectura, y con la quinta calcular los rangos de cada eje y comprobar el centro */
int tp_calibrar_punto(uint32_t dato)
{
	(void)dato;
	return (++cal_siguiente < TP_PUNTOS) ? TP_CAL_FALTAN : TP_CAL_MAL;
}
