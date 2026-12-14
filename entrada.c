/*********************************************************************************************
* Fichero:		entrada.c
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:		maquina de estados de la entrada de jugada (INICIO, FILA, COLUMNA, CONFIRMAR)
* Version:	3.0
*********************************************************************************************/

/*--- ficheros de cabecera ---*/
#include "entrada.h"
#include "timer.h"
#include "timer2.h"
#include "lista.h"
#include "eventos.h"
#include "8led.h"
#include "led.h"
#include "teclado.h"
#include "reversi8_2026.h"

/*--- constantes ---*/
/* Indices de los simbolos en la tabla Symbol de 8led.c: D8Led_symbol recibe el indice, no el bitmap.
 * Los digitos 0-7 se muestran con su propio valor como indice (P3: filas y columnas 0..7 como en el LCD) */
#define SIMBOLO_C		12
#define SIMBOLO_F		15
#define SIMBOLO_BLANK	16

/* Led izquierdo de la placa = led1 (bit 9 de PDATB), verificado en la placa */
#define LED_ON()		led1_on()
#define LED_OFF()		led1_off()

#define MANTENIDO_MS	500		// pulsacion larga: pasado este tiempo empieza el autoincremento
#define AUTOINC_MS		300		// periodo del autoincremento
#define PARPADEO_MS		167		// medio periodo del parpadeo: 3 veces por segundo
#define CONMUTACIONES	18		// 3 s de parpadeo / 167 ms
#define SIN_VALOR		(-1)	// n antes de la primera pulsacion del izquierdo

/*--- variables globales del modulo ---*/
/* P3: solo las tocan las funciones de este modulo, que llama siempre el programa principal (pantalla.c,
 * al sacar los eventos de la cola). Ya no hay RSI de por medio: no hace falta exclusion mutua */
enum { INICIO, FILA, COLUMNA, CONFIRMAR };
enum { IZQ_LIBRE, IZQ_ESPERA, IZQ_AUTO };	// boton izquierdo: suelto, esperando los 0,5 s, autoincrementando

static volatile int estado = INICIO;
static volatile int subestado = IZQ_LIBRE;
static volatile int n = SIN_VALOR;			// valor elegido (0-7); SIN_VALOR = aun no se ha pulsado el izquierdo
static volatile int fila_elegida = 0;		// 0-7
static volatile int columna_elegida = 0;	// 0-7
static volatile int parpadeos = 0;			// conmutaciones del led que quedan en CONFIRMAR
static volatile int led_encendido = 0;

/* Jugada confirmada (indices 0-7), pendiente de que la recoja entrada_jugada_lista */
static volatile int jugada_lista = 0;
static volatile int jugada_fila = 0;
static volatile int jugada_columna = 0;

/*--- codigo de las funciones ---*/
static void apilar(uint8_t id)
{
	guardar_eventos(id, timer2_leer());
}

static void siguiente_valor(void)
{
	n = (n + 1) % 8;			// SIN_VALOR -> 0 -> 1 ... -> 7 -> 0
	D8Led_symbol(n);
}

static void led_conmutar(void)
{
	led_encendido = !led_encendido;
	if (led_encendido)
		LED_ON();
	else
		LED_OFF();
}

/* Vuelve a pedir una fila nueva: 8led = F, sin valor elegido */
static void volver_a_fila(void)
{
	estado = FILA;
	subestado = IZQ_LIBRE;
	n = SIN_VALOR;
	D8Led_symbol(SIMBOLO_F);
}

/* Casilla elegida: la ficha parpadea 3 s y, si nadie cancela, es la jugada */
static void empezar_parpadeo(void)
{
	estado = CONFIRMAR;
	parpadeos = CONMUTACIONES;
	led_encendido = 1;
	LED_ON();
	D8Led_symbol(3);					// M5: cuenta atras de los 3 s (3, 2, 1) en lugar de la columna
	temporizador_entrada_programar(PARPADEO_MS, 1);
}

/* Boton derecho con un valor elegido */
static void confirmar(void)
{
	if (estado == COLUMNA && !reversi8_jugada_valida(fila_elegida, n))
	{								// P3 (A5): casilla ocupada o que no voltea: otra fila
		apilar(EV_JUGADA_INVALIDA);
		volver_a_fila();
	}
	else if (estado == FILA)		// E2
	{
		fila_elegida = n;
		estado = COLUMNA;
		n = SIN_VALOR;
		D8Led_symbol(SIMBOLO_C);
	}
	else							// E3: el 8led sigue mostrando la columna
	{
		columna_elegida = n;
		empezar_parpadeo();
	}
}

/* E4a: se cancela la jugada mientras parpadea el led */
static void cancelar(void)
{
	temporizador_entrada_parar();
	led_encendido = 0;
	LED_OFF();
	apilar(EV_JUGADA_CANCELADA);
	volver_a_fila();
}

void entrada_inicializar(void)
{
	temporizador_entrada_parar();	// P3: tambien al acabar una partida (puede quedar un parpadeo o autoincremento)
	led_encendido = 0;
	LED_OFF();
	estado = INICIO;
	subestado = IZQ_LIBRE;
	n = SIN_VALOR;
	jugada_lista = 0;
	D8Led_symbol(SIMBOLO_BLANK);	// el guion pide el 8led apagado al principio
}

void entrada_empezar(void)
{
	volver_a_fila();
}

/* Tactil (A5): la casilla elegida llega de golpe, saltandose FILA y COLUMNA */
int entrada_proponer(int fila, int columna)
{
	if (estado != FILA && estado != COLUMNA)	// no se espera jugada: INICIO o ya confirmando
		return 0;

	temporizador_entrada_parar();				// por si el izquierdo estaba autoincrementando
	subestado = IZQ_LIBRE;
	if (!reversi8_jugada_valida(fila, columna))
	{
		apilar(EV_JUGADA_INVALIDA);
		volver_a_fila();
		return 0;
	}
	fila_elegida = fila;
	columna_elegida = columna;
	n = columna;								// el 8led muestra la columna, como al confirmar con botones
	D8Led_symbol(n);
	empezar_parpadeo();
	return 1;
}

/* Tactil (A6): tocar la pantalla mientras parpadea cancela la jugada */
int entrada_cancelar(void)
{
	if (estado != CONFIRMAR)
		return 0;
	cancelar();
	return 1;
}

int entrada_seleccion(int *fila, int *columna)
{
	*fila = (estado == FILA) ? n : fila_elegida;
	*columna = (estado == COLUMNA) ? n : columna_elegida;

	switch (estado)
	{
	case FILA:
		return (n == SIN_VALOR) ? SEL_NADA : SEL_FILA;
	case COLUMNA:
		return (n == SIN_VALOR) ? SEL_FILA : SEL_CASILLA;
	case CONFIRMAR:
		return led_encendido ? SEL_FICHA_ON : SEL_FICHA_OFF;
	default:
		return SEL_NADA;
	}
}

void entrada_boton_pulsado(int boton)
{
	switch (estado)
	{
	case INICIO:					// E1: cualquier boton empieza la partida
		volver_a_fila();
		break;

	case FILA:
	case COLUMNA:
		if (boton == BOTON_IZQ)
		{
			siguiente_valor();
			subestado = IZQ_ESPERA;
			temporizador_entrada_programar(MANTENIDO_MS, 0);
		}
		else if (n != SIN_VALOR)	// derecho: sin valor elegido no hay nada que confirmar
			confirmar();
		break;

	case CONFIRMAR:					// E4a: cualquier boton cancela la jugada
		cancelar();
		break;

	default:
		break;
	}
}

/* Teclado matricial (opcional): el numero se elige con una sola pulsacion. OK hace lo mismo que el
 * boton derecho, NO vuelve a pedir la fila. En CONFIRMAR solo NO cancela: asi un OK de mas no
 * deshace la jugada que se acaba de confirmar */
void entrada_tecla(int tecla)
{
	switch (estado)
	{
	case INICIO:					// E1: cualquier tecla empieza la partida
		volver_a_fila();
		break;

	case FILA:
	case COLUMNA:
		if (tecla == TECLA_OK)
		{
			if (n != SIN_VALOR)
				confirmar();
		}
		else if (tecla == TECLA_NO)
			volver_a_fila();
		else						// teclas 1-8 -> valores 0-7 (el 8led muestra 0-7)
		{
			n = tecla - 1;
			D8Led_symbol(n);
		}
		break;

	case CONFIRMAR:
		if (tecla == TECLA_NO)
			cancelar();
		break;

	default:
		break;
	}
}

void entrada_boton_soltado(int boton)
{
	/* subestado solo deja de ser IZQ_LIBRE en FILA y COLUMNA */
	if (boton == BOTON_IZQ && subestado != IZQ_LIBRE)
	{
		temporizador_entrada_parar();
		subestado = IZQ_LIBRE;
	}
}

void entrada_temporizador(void)
{
	switch (estado)
	{
	case FILA:
	case COLUMNA:
		if (subestado == IZQ_LIBRE)		// aviso que ya no esperabamos (llego tras parar el temporizador)
			break;
		if (subestado == IZQ_ESPERA)	// pasaron los 0,5 s: a partir de aqui cada 300 ms
		{
			subestado = IZQ_AUTO;
			temporizador_entrada_programar(AUTOINC_MS, 1);
		}
		siguiente_valor();
		break;

	case CONFIRMAR:
		led_conmutar();
		parpadeos--;
		if (parpadeos > 0)
			D8Led_symbol((parpadeos + 5) / 6);	// M5: 18..13 -> 3, 12..7 -> 2, 6..1 -> 1
		if (parpadeos == 0)				// E4b: pasaron los 3 s sin cancelar
		{
			temporizador_entrada_parar();
			led_encendido = 0;
			LED_OFF();
			jugada_fila = fila_elegida;
			jugada_columna = columna_elegida;
			jugada_lista = 1;
			apilar(EV_JUGADA_CONFIRMADA);
			volver_a_fila();
		}
		break;

	default:							// INICIO: aviso que no esperabamos
		break;
	}
}

int entrada_jugada_lista(int *fila, int *columna)
{
	if (!jugada_lista)
		return 0;

	*fila = jugada_fila;
	*columna = jugada_columna;
	jugada_lista = 0;
	return 1;
}
