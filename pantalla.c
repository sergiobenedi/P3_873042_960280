/*********************************************************************************************
* Fichero:		pantalla.c
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:		interfaz del juego en el LCD: bucle de eventos, pantallas y repintado por DMA
* Version:	3.0
*********************************************************************************************/

/*--- ficheros de cabecera ---*/
#include <string.h>
#include "pantalla.h"
#include "cola.h"
#include "eventos.h"
#include "entrada.h"
#include "reversi8_2026.h"
#include "timer2.h"
#include "lcd.h"
#include "tp.h"
#include "teclado.h"
#include "timer.h"

/*--- constantes ---*/
/* Tablero a la izquierda, lo mas grande posible: 8 celdas de 28 px = 224 px, con 12 px arriba y a la
 * izquierda para los numeros 0-7. Ocupa x, y = 12..236; el panel derecho empieza en x = 244 */
#define LADO		224
#define CELDA		(LADO / 8)
#define X0			12
#define Y0			12
#define X_PANEL		244
#define RADIO		(CELDA / 2 - 3)		// ficha del panel

/* Zoom (A5): el tablero se ve entero (celdas de 28 px) o un cuadrante de 4x4 (celdas de 56 px) en el
 * mismo hueco. Los cuadrantes se numeran 0 1 / 2 3 */
#define SIN_ZOOM	(-1)

/* M7: 1 = la CPU duerme (modo IDLE) cuando no hay nada que hacer; 0 = espera activa como antes */
#define DORMIR		1

#define US_POR_S	1000000
#define US_POR_MS	1000

#define CRUZ			8		// medio brazo de las cruces (px)

/* Tras cambiar de pantalla (o de cruz) se ignora lo que llegue durante este tiempo: el dedo o el
 * boton que acaban de cambiarla siguen rebotando y no deben contar como una orden nueva */
#define GUARDA_US		500000

/* Comprobacion de la calibracion: cada toque deja una marca (las MARCAS ultimas) y dos recuadros
 * abajo dejan repetir la calibracion o seguir. Entre las cruces de abajo (y = 219) y la del centro */
#define MARCAS		24
#define BTN_Y0		170
#define BTN_Y1		196
#define REP_X0		50
#define REP_X1		150
#define SEG_X0		170
#define SEG_X1		270

/* M8: recuadro del panel que repite la calibracion en plena partida (solo si el tactil esta calibrado) */
#define REC_X0		244
#define REC_X1		316
#define REC_Y0		220
#define REC_Y1		234

enum { MODO_INICIO, MODO_PARTIDA, MODO_FIN, MODO_CALIBRACION, MODO_COMPROBACION };

/*--- variables globales del modulo ---*/
/* Solo las toca el programa principal (las RSI se comunican por la cola de eventos) */
static int modo = MODO_INICIO;
static int cal_punto = 0;			// MODO_CALIBRACION: toque que se pide (0..TP_PUNTOS * TP_TOQUES - 1)
static int cal_mal = 0;				// MODO_CALIBRACION: la ultima vuelta se rechazo
static int marca[MARCAS][2];		// MODO_COMPROBACION: toques (x, y), en anillo
static int n_marcas = 0;			// toques recibidos (si pasa de MARCAS, se pisan los mas antiguos)
static int repetir = 0;				// MODO_COMPROBACION: se pidio calibrar otra vez
static int aviso = 0;				// M1: PASA_HUMANO / PASA_MAQUINA hasta que el humano juegue, o 0
static int ult_f = -1, ult_c = -1;	// M4: ultima jugada de la maquina (-1: ninguna)
static unsigned int t_pantalla = 0;	// ultimo cambio de pantalla, de cruz o toque aceptado (timer2_leer)
static int zoom = SIN_ZOOM;			// MODO_PARTIDA: cuadrante ampliado (0..3) o SIN_ZOOM
static int sucia = 0;				// hay cambios que no se han pintado
static int dma_en_curso = 0;		// lanzado un DMA y aun no ha llegado EV_LCD_FIN
static int pulsado = 0;				// en MODO_INICIO / MODO_FIN: ha llegado una pulsacion
static int trabajo_pendiente = 0;	// la proxima vuelta de atender cuenta como calculo, no como espera

/* Tiempos en us de timer2_leer (desborda a los ~71 min) */
static unsigned int t_partida = 0;	// inicio de la partida
static unsigned int t_fin = 0;		// fin de la partida: congela el panel en MODO_FIN
static unsigned int t_anterior = 0;	// fin de la vuelta anterior de atender
static unsigned int calculo_us = 0;	// tiempo de la partida calculando y pintando (sin esperas ni reloj)
static unsigned int segundos_pintados = 0;

/* M6: estadisticas de la partida (jugadas de cada uno y tiempo que tarda la maquina en elegir) */
static int recalibrar = 0;			// M8: se toco el recuadro Recalibrar
static unsigned int n_humano = 0;
static unsigned int n_maquina = 0;
static unsigned int calc_maquina_us = 0;
static unsigned int t_calc = 0;		// inicio del calculo de la maquina en curso

/*--- dibujo ---*/
/* Escribe v en decimal en s (sin signo). Sustituye a itoa, que no esta en la biblioteca */
static void uitoa(unsigned int v, char *s)
{
	char tmp[10];
	int i = 0;

	do {
		tmp[i++] = '0' + v % 10;
		v /= 10;
	} while (v);
	while (i)
		*s++ = tmp[--i];
	*s = '\0';
}

static void texto6x8(int x, int y, const char *s)
{
	Lcd_DspAscII6x8(x, y, BLACK, (INT8U *) s);
}

static void texto8x16(int x, int y, const char *s)
{
	Lcd_DspAscII8x16(x, y, BLACK, (INT8U *) s);
}

/* valor seguido de sufijo, en la fuente grande */
static void numero8x16(int x, int y, unsigned int valor, const char *sufijo)
{
	char txt[20];

	uitoa(valor, txt);
	strcat(txt, sufijo);
	texto8x16(x, y, txt);
}

/* Lo que se ve del tablero: n x n casillas desde (f0, c0), con celdas de LADO / n px */
static int vista_n(void)  { return (zoom == SIN_ZOOM) ? 8 : 4; }
static int vista_f0(void) { return (zoom == SIN_ZOOM) ? 0 : (zoom / 2) * 4; }
static int vista_c0(void) { return (zoom == SIN_ZOOM) ? 0 : (zoom % 2) * 4; }

/* fila y columna son de la vista (0..n - 1) */
static void pintar_ficha(int fila, int columna, int celda, char ficha)
{
	int x = X0 + columna * celda + celda / 2;
	int y = Y0 + fila * celda + celda / 2;

	if (ficha == FICHA_NEGRA)
		Lcd_Draw_Circle(x, y, celda / 2 - 3, BLACK, BLACK);
	else if (ficha == FICHA_BLANCA)
		Lcd_Draw_Circle(x, y, celda / 2 - 3, WHITE, BLACK);
}

static void pintar_inicio(void)
{
	static const char * const lineas[] = {
		"Juegas con negras contra la maquina.",
		"",
		"Botones: el izquierdo cambia la fila o",
		"la columna (8led), el derecho confirma.",
		"Pantalla: toca un cuarto del tablero",
		"para ampliarlo y despues la casilla.",
		"",
		"La ficha elegida parpadea 3 s: toca la",
		"pantalla o pulsa un boton para cancelar.",
	};
	unsigned int i;

	texto8x16(124, 20, "REVERSI 8");
	for (i = 0; i < sizeof(lineas) / sizeof(lineas[0]); i++)
		texto6x8(40, 56 + 12 * i, lineas[i]);
	Lcd_Draw_Box(60, 190, 260, 222, BLACK);
	texto8x16(72, 198, "Pulsa pantalla o boton");
}

/* Cruz centrada en (x, y), recortada a la pantalla: LCD_PutPixel no recorta (ver PRACTICA3.md 2.4) */
static void pintar_cruz(int x, int y)
{
	int x0 = (x < CRUZ) ? 0 : x - CRUZ, x1 = (x + CRUZ > LCD_XSIZE - 1) ? LCD_XSIZE - 1 : x + CRUZ;
	int y0 = (y < CRUZ) ? 0 : y - CRUZ, y1 = (y + CRUZ > LCD_YSIZE - 1) ? LCD_YSIZE - 1 : y + CRUZ;

	Lcd_Draw_HLine(x0, x1, y, BLACK, 1);
	Lcd_Draw_VLine(y0, y1, x, BLACK, 1);
}

/* A5: una cruz en cada esquina y en el centro, de una en una */
static void pintar_calibracion(void)
{
	int x, y;
	char txt[16] = "Punto ";

	tp_calibrar_pos(cal_punto / TP_TOQUES, &x, &y);
	pintar_cruz(x, y);
	texto8x16(96, 52, "CALIBRACION");
	uitoa(cal_punto / TP_TOQUES + 1, txt + 6);
	strcat(txt, " de ");
	uitoa(TP_PUNTOS, txt + strlen(txt));
	texto8x16(104, 72, txt);
	strcpy(txt, "Toque ");
	uitoa(cal_punto % TP_TOQUES + 1, txt + strlen(txt));
	strcat(txt, " de ");
	uitoa(TP_TOQUES, txt + strlen(txt));
	texto6x8(76, 96, "Toca el centro de la cruz");
	texto6x8(76, 108, txt);
	if (cal_mal)
	{
		int e = tp_calibrar_error();
		char msg[32];

		if (e >= 0)
		{
			strcpy(msg, "No cuadra: centro a ");
			uitoa(e, msg + strlen(msg));
			strcat(msg, " px");
		}
		else
			strcpy(msg, "No cuadra: esquinas mal");
		texto6x8(52, 150, msg);
		texto6x8(52, 162, "Repite desde el punto 1");
	}
	texto6x8(52, 212, "Tecla OK: jugar solo con botones");
}

/* Las 5 cruces como referencia y una marca donde cree el tactil que se ha tocado: si no coinciden,
 * Repetir. Las marcas se recortan para que el circulo quepa en el buffer */
static void pintar_comprobacion(void)
{
	int i, x, y, n = (n_marcas < MARCAS) ? n_marcas : MARCAS;

	for (i = 0; i < TP_PUNTOS; i++)
	{
		tp_calibrar_pos(i, &x, &y);
		pintar_cruz(x, y);
	}
	for (i = 0; i < n; i++)
		Lcd_Draw_Circle(marca[i][0], marca[i][1], 3, DARKGRAY, BLACK);
	texto8x16(96, 40, "COMPROBACION");
	texto6x8(52, 64, "Toca por la pantalla y mira que la");
	texto6x8(52, 76, "marca cae donde pones el dedo");
	Lcd_Draw_Box(REP_X0, BTN_Y0, REP_X1, BTN_Y1, BLACK);
	texto8x16(REP_X0 + 20, BTN_Y0 + 5, "Repetir");
	Lcd_Draw_Box(SEG_X0, BTN_Y0, SEG_X1, BTN_Y1, BLACK);
	texto8x16(SEG_X0 + 28, BTN_Y0 + 5, "Seguir");
}

static void pintar_tablero(void)
{
	int n = vista_n(), celda = LADO / n, f0 = vista_f0(), c0 = vista_c0();
	int i, c, fs = 0, cs = 0, sel;
	char num[2] = "0";

	sel = (modo == MODO_PARTIDA) ? entrada_seleccion(&fs, &cs) : SEL_NADA;
	fs -= f0;							// la seleccion, en casillas de la vista (puede caer fuera)
	cs -= c0;

	/* Fondo de la seleccion de los botones: fila en gris claro y casilla en gris oscuro */
	if ((sel == SEL_FILA || sel == SEL_CASILLA) && fs >= 0 && fs < n)
		LcdClrRect(X0, Y0 + fs * celda, X0 + LADO, Y0 + (fs + 1) * celda, LIGHTGRAY);
	if (sel == SEL_CASILLA && fs >= 0 && fs < n && cs >= 0 && cs < n)
		LcdClrRect(X0 + cs * celda, Y0 + fs * celda, X0 + (cs + 1) * celda, Y0 + (fs + 1) * celda, DARKGRAY);

	for (i = 0; i <= n; i++)
	{
		/* sin zoom, las lineas del medio se marcan: separan los 4 cuadrantes que se pueden ampliar */
		int ancho = (zoom == SIN_ZOOM && i == n / 2) ? 2 : 1;

		Lcd_Draw_HLine(X0, X0 + LADO, Y0 + i * celda, BLACK, ancho);
		Lcd_Draw_VLine(Y0, Y0 + LADO, X0 + i * celda, BLACK, ancho);
	}
	for (i = 0; i < n; i++)
	{
		num[0] = '0' + c0 + i;
		texto6x8(X0 + i * celda + celda / 2 - 3, 1, num);		// columnas, arriba
		num[0] = '0' + f0 + i;
		texto6x8(3, Y0 + i * celda + celda / 2 - 5, num);		// filas, a la izquierda
		for (c = 0; c < n; c++)
		{
			pintar_ficha(i, c, celda, reversi8_casilla(f0 + i, c0 + c));
			/* M2: punto gris en cada casilla donde puede jugar el humano */
			if (modo == MODO_PARTIDA && reversi8_jugada_valida(f0 + i, c0 + c))
				Lcd_Draw_Circle(X0 + c * celda + celda / 2, Y0 + i * celda + celda / 2,
				                celda / 8, DARKGRAY, DARKGRAY);
		}
	}

	/* M4: la ultima jugada de la maquina, con dos recuadros dentro de su celda */
	if (ult_f - f0 >= 0 && ult_f - f0 < n && ult_c - c0 >= 0 && ult_c - c0 < n)
	{
		int x = X0 + (ult_c - c0) * celda, y = Y0 + (ult_f - f0) * celda;

		Lcd_Draw_Box(x + 1, y + 1, x + celda - 1, y + celda - 1, BLACK);
		Lcd_Draw_Box(x + 2, y + 2, x + celda - 2, y + celda - 2, BLACK);
	}

	/* A6: la ficha elegida parpadea en su celda, recuadrada para que se vea tambien apagada */
	if ((sel == SEL_FICHA_ON || sel == SEL_FICHA_OFF) && fs >= 0 && fs < n && cs >= 0 && cs < n)
	{
		Lcd_Draw_Box(X0 + cs * celda + 2, Y0 + fs * celda + 2,
		             X0 + (cs + 1) * celda - 2, Y0 + (fs + 1) * celda - 2, BLACK);
		if (sel == SEL_FICHA_ON)
			pintar_ficha(fs, cs, celda, FICHA_NEGRA);
	}
}

/* segundos en formato mm:ss (timer2 desborda a los ~71 min: bastan dos cifras); txt de 6 bytes */
static void mmss(char *txt, unsigned int s)
{
	strcpy(txt, "00:00");
	txt[0] += s / 600 % 10;
	txt[1] += s / 60 % 10;
	txt[3] += s % 60 / 10;
	txt[4] += s % 10;
}

static void reloj8x16(int x, int y, unsigned int s)
{
	char txt[6];

	mmss(txt, s);
	texto8x16(x, y, txt);
}

static void contar_fichas(int *negras, int *blancas)
{
	int f, c;

	*negras = *blancas = 0;
	for (f = 0; f < 8; f++)
		for (c = 0; c < 8; c++)
		{
			if (reversi8_casilla(f, c) == FICHA_NEGRA)
				(*negras)++;
			else if (reversi8_casilla(f, c) == FICHA_BLANCA)
				(*blancas)++;
		}
}

/* Panel derecho. A7: tiempo total de la partida y tiempo de calculo. M3: marcador y turno */
static void pintar_panel(void)
{
	unsigned int total = ((modo == MODO_FIN) ? t_fin : timer2_leer()) - t_partida;
	int negras, blancas;

	texto6x8(X_PANEL, 10, "Tiempo");
	reloj8x16(X_PANEL, 22, total / US_POR_S);
	texto6x8(X_PANEL, 50, "Calculo");
	numero8x16(X_PANEL, 62, calculo_us / US_POR_MS, " ms");

	contar_fichas(&negras, &blancas);
	texto6x8(X_PANEL, 98, "Marcador");
	Lcd_Draw_Circle(X_PANEL + RADIO, 122, RADIO, BLACK, BLACK);
	numero8x16(X_PANEL + 28, 114, negras, "");
	Lcd_Draw_Circle(X_PANEL + RADIO, 150, RADIO, WHITE, BLACK);
	numero8x16(X_PANEL + 28, 142, blancas, "");

	if (modo == MODO_PARTIDA)	// solo se pinta esperando al humano: la maquina responde en el acto
	{
		texto6x8(X_PANEL, 168, "Turno");
		Lcd_Draw_Circle(X_PANEL + RADIO, 192, RADIO, BLACK, BLACK);
		texto8x16(X_PANEL + 28, 184, "Tu");
		if (aviso)					// M1: ancho del panel = 12 letras de 6 px
			texto6x8(X_PANEL, 208, (aviso == PASA_HUMANO) ? "Pasas turno" : "Maquina pasa");
		if (tp_calibrado())			// M8
		{
			Lcd_Draw_Box(REC_X0, REC_Y0, REC_X1, REC_Y1, BLACK);
			texto6x8(REC_X0 + 6, REC_Y0 + 3, "Recalibrar");
		}
	}
}

/* A8: recuadro con el resultado encima del tablero final */
static void pintar_fin(void)
{
	int negras, blancas;
	char txt[32];

	contar_fichas(&negras, &blancas);
	LcdClrRect(24, 60, 224, 188, WHITE);
	Lcd_Draw_Box(24, 60, 224, 188, BLACK);
	Lcd_Draw_Box(26, 62, 222, 186, BLACK);
	texto8x16(36, 70, (negras > blancas) ? "HAS GANADO" : (negras < blancas) ? "HAS PERDIDO" : "EMPATE");
	strcpy(txt, "Negras ");
	uitoa(negras, txt + strlen(txt));
	strcat(txt, "   Blancas ");
	uitoa(blancas, txt + strlen(txt));
	texto6x8(36, 98, txt);
	/* M6 */
	strcpy(txt, "Jugadas: ");
	uitoa(n_humano, txt + strlen(txt));
	strcat(txt, " tuyas, ");
	uitoa(n_maquina, txt + strlen(txt));
	strcat(txt, " maquina");
	texto6x8(36, 110, txt);
	strcpy(txt, "Calculo medio: ");
	uitoa(n_maquina ? calc_maquina_us / n_maquina : 0, txt + strlen(txt));
	strcat(txt, " us");
	texto6x8(36, 122, txt);
	strcpy(txt, "Duracion: ");
	mmss(txt + strlen(txt), (t_fin - t_partida) / US_POR_S);
	texto6x8(36, 134, txt);
	texto6x8(36, 160, "Toca la pantalla para");
	texto6x8(36, 172, "jugar de nuevo");
}

/* Redibuja la pantalla entera en el buffer virtual a partir del estado (sin repintados parciales) */
static void pintar(void)
{
	Lcd_Clr();
	if (modo == MODO_CALIBRACION)
		pintar_calibracion();
	else if (modo == MODO_COMPROBACION)
		pintar_comprobacion();
	else if (modo == MODO_INICIO)
		pintar_inicio();
	else
	{
		pintar_tablero();
		pintar_panel();
		if (modo == MODO_FIN)
			pintar_fin();
	}
}

/*--- bucle de eventos ---*/
/* Ya ha pasado la guarda de la pantalla o la cruz actual */
static int guarda_pasada(void)
{
	return timer2_leer() - t_pantalla >= GUARDA_US;
}

/* Calibracion: cada toque es la lectura de la cruz que se pide. La tecla OK la omite: se juega solo
 * con botones y el tactil queda desactivado (tp_calibrado() = 0) */
static void tratar_calibracion(uint8_t id, uint32_t dato)
{
	int res;

	if (!guarda_pasada())
		return;
	if (id == EV_TECLA && dato == TECLA_OK)		// solo OK la omite: los botones y otras teclas dan falsas pulsaciones
		pulsado = 1;
	if (id != EV_TOQUE)
		return;

	res = tp_calibrar_punto(dato);
	if (res == TP_CAL_OK)
		pulsado = 1;						// acabada: a la pantalla inicial
	else
	{
		cal_punto = (res == TP_CAL_FALTAN) ? cal_punto + 1 : 0;	// si no cuadra, otra vez desde el primero
		cal_mal = (res == TP_CAL_MAL);
		t_pantalla = timer2_leer();
	}
	sucia = 1;
}

/* Comprobacion: un toque en un recuadro elige; en cualquier otro sitio deja una marca. Un boton sigue */
static void tratar_comprobacion(uint8_t id, uint32_t dato)
{
	int x = TP_X(dato), y = TP_Y(dato), i;

	if (!guarda_pasada())
		return;
	if (id == EV_PULSACION || id == EV_TECLA)
		pulsado = 1;
	if (id != EV_TOQUE)
		return;

	if (y >= BTN_Y0 && y <= BTN_Y1 && x >= REP_X0 && x <= REP_X1)
		repetir = pulsado = 1;
	else if (y >= BTN_Y0 && y <= BTN_Y1 && x >= SEG_X0 && x <= SEG_X1)
		pulsado = 1;
	else
	{
		i = n_marcas++ % MARCAS;
		marca[i][0] = (x < 4) ? 4 : ((x > LCD_XSIZE - 5) ? LCD_XSIZE - 5 : x);
		marca[i][1] = (y < 4) ? 4 : ((y > LCD_YSIZE - 5) ? LCD_YSIZE - 5 : y);
		sucia = 1;
	}
}

/* Un toque en partida (A5, A6). Parpadeando, cancela. Con el tablero entero, el cuadrante tocado se
 * amplia. Con zoom, la casilla tocada es la jugada y se vuelve al tablero entero; fuera del tablero
 * tambien se vuelve (sin jugada) */
static void toque_partida(uint32_t dato)
{
	int x = TP_X(dato) - X0, y = TP_Y(dato) - Y0, celda = LADO / vista_n();

	if (!tp_calibrado() || !guarda_pasada())
		return;
	t_pantalla = timer2_leer();				// el rebote de levantar el dedo no cuenta como otro toque

	if (TP_X(dato) >= REC_X0 && TP_X(dato) <= REC_X1 && TP_Y(dato) >= REC_Y0 && TP_Y(dato) <= REC_Y1)
	{
		recalibrar = 1;						// M8: lo atiende pantalla_esperar_jugada
		return;
	}
	if (entrada_cancelar())
		return;
	if (x < 0 || y < 0 || x >= LADO || y >= LADO)
		zoom = SIN_ZOOM;
	else if (zoom == SIN_ZOOM)
		zoom = (y / celda / 4) * 2 + x / celda / 4;
	else
	{
		entrada_proponer(vista_f0() + y / celda, vista_c0() + x / celda);
		zoom = SIN_ZOOM;
	}
}

/* Reparte un evento de la cola. Todo lo que cambia algo visible deja la pantalla sucia */
static void tratar(uint8_t id, uint32_t dato)
{
	if (id == EV_LCD_FIN)			// A1: ya se puede volver a pintar y lanzar otro DMA
	{
		dma_en_curso = 0;
		return;
	}
	if (modo == MODO_CALIBRACION)
	{
		tratar_calibracion(id, dato);
		return;
	}
	if (modo == MODO_COMPROBACION)
	{
		tratar_comprobacion(id, dato);
		return;
	}
	if (modo != MODO_PARTIDA)		// pantalla inicial o final: solo interesa que se pulse algo
	{
		if (guarda_pasada() && (id == EV_PULSACION || id == EV_TECLA || (id == EV_TOQUE && tp_calibrado())))
			pulsado = 1;
		return;
	}
	if (id == EV_PULSACION || id == EV_TECLA)
		zoom = SIN_ZOOM;				// los botones trabajan sobre el tablero entero
	switch (id)
	{
	case EV_PULSACION:	entrada_boton_pulsado(dato);	break;
	case EV_SUELTA:		entrada_boton_soltado(dato);	break;
	case EV_TECLA:		entrada_tecla(dato);			break;
	case EV_TIMER1:		entrada_temporizador();			break;
	case EV_TOQUE:		toque_partida(dato);			break;
	default:			break;
	}
	sucia = 1;
}

/* Una vuelta del bucle de espera: un evento como mucho y, si hace falta y el DMA esta libre, repintar.
 * Profiling (A7): cada vuelta mide desde el final de la anterior y solo suma al calculo si ha
 * trabajado: atender un evento o repintar por un cambio. El repintado que solo avanza el reloj no
 * cuenta (si no, el calculo creceria mientras el usuario piensa). Lo que pasa fuera (reversi8
 * calculando) lo suma la primera vuelta al volver (trabajo_pendiente) o pantalla_fin */
static void atender(void)
{
	uint8_t id;
	uint32_t dato;
	unsigned int ahora, segundos;
	int trabajo = trabajo_pendiente;
	int reloj = 0;				// ha cambiado el segundo y no se ha pintado
	int ocupado = 0;			// M7: en esta vuelta ha habido un evento o se ha pintado

	trabajo_pendiente = 0;
	if (cola_desencolar(&id, &dato))
	{
		ocupado = 1;
		tratar(id, dato);
		if (id != EV_LCD_FIN)
			trabajo = 1;
	}

	if (modo == MODO_PARTIDA)		// el tiempo de partida se repinta cada segundo
	{
		segundos = (timer2_leer() - t_partida) / US_POR_S;
		reloj = (segundos != segundos_pintados);
	}

	/* A1: nunca se pinta ni se lanza un DMA con otro en curso. Lo pendiente no se pierde: sucia y
	 * el segundo sin pintar se mantienen y se pinta, con el estado de ese momento, tras EV_LCD_FIN */
	if ((sucia || reloj) && !dma_en_curso)
	{
		if (sucia)
			trabajo = 1;
		sucia = 0;
		if (reloj)
			segundos_pintados = segundos;
		pintar();
		dma_en_curso = 1;
		Lcd_Dma_Trans();
		ocupado = 1;
	}

	/* M7: nada que hacer: la CPU duerme hasta la proxima interrupcion (fin del DMA, toque, boton,
	 * temporizador o el latido de 20 ms). Antes de medir el tiempo: dormir no es calcular */
	if (!ocupado && DORMIR)
		cpu_dormir();

	ahora = timer2_leer();
	if (modo == MODO_PARTIDA && trabajo)
		calculo_us += ahora - t_anterior;
	t_anterior = ahora;
}

/* Calibracion: hasta que se tocan las 5 cruces o se pulsa un boton */
static void calibrar(void)
{
	modo = MODO_CALIBRACION;
	pulsado = 0;
	sucia = 1;
	cal_punto = 0;
	cal_mal = 0;
	t_pantalla = timer2_leer();
	tp_calibrar_inicio();
	while (!pulsado)
		atender();
}

/* Pantalla de comprobacion tras calibrar bien. Devuelve 1 si se pidio repetir la calibracion */
static int comprobar(void)
{
	modo = MODO_COMPROBACION;
	pulsado = repetir = n_marcas = 0;
	sucia = 1;
	t_pantalla = timer2_leer();			// guarda: el dedo del ultimo punto aun se levanta
	while (!pulsado)
		atender();
	return repetir;
}

/* Calibra y comprueba hasta que se acepta o se omite con OK */
static void calibrar_todo(void)
{
	do
		calibrar();
	while (tp_calibrado() && comprobar());		// si no se omitio, se comprueba y se puede repetir
}

/* M8: repite la calibracion en plena partida y vuelve a la jugada que se esperaba (el tiempo corre) */
static void recalibrar_partida(void)
{
	recalibrar = 0;
	entrada_inicializar();			// para un parpadeo o autoincremento en curso
	calibrar_todo();
	modo = MODO_PARTIDA;
	zoom = SIN_ZOOM;
	sucia = 1;
	t_pantalla = t_anterior = timer2_leer();
	entrada_empezar();
}

/* Muestra la pantalla de modo hasta que se pulsa algo y empieza una partida nueva */
static void esperar_pulsacion(int nuevo_modo)
{
	modo = nuevo_modo;
	pulsado = 0;
	sucia = 1;
	t_pantalla = timer2_leer();
	entrada_inicializar();			// 8led apagado; para parpadeos o autoincrementos que quedaran
	while (!pulsado)
		atender();

	modo = MODO_PARTIDA;
	zoom = SIN_ZOOM;
	t_partida = t_anterior = t_pantalla = timer2_leer();	// guarda: el toque que empieza no cuenta como jugada
	calculo_us = 0;
	segundos_pintados = 0;
	aviso = 0;
	ult_f = ult_c = -1;
	n_humano = n_maquina = calc_maquina_us = 0;
	entrada_empezar();				// 8led = F: pide la fila
}

/*--- funciones visibles ---*/
void pantalla_inicializar(void)
{
	Lcd_Init();
	Lcd_Clr();
	Lcd_Active_Clr();
	tp_init();						// despues de Lcd_Init: comparten el puerto E
}

void pantalla_inicio(void)
{
	calibrar_todo();				// al encender o resetear, siempre; despues solo con el recuadro Recalibrar (M8)
	esperar_pulsacion(MODO_INICIO);
}

void pantalla_esperar_jugada(int *fila, int *columna)
{
	sucia = 1;						// la maquina ha movido
	zoom = SIN_ZOOM;
	trabajo_pendiente = 1;			// lo que ha calculado reversi8 desde la ultima vuelta
	while (!entrada_jugada_lista(fila, columna))
	{
		atender();
		if (recalibrar)
			recalibrar_partida();
	}
	n_humano++;
	aviso = 0;					// el humano ya ha jugado: los avisos y la marca de la maquina caducan
	ult_f = ult_c = -1;
}

void pantalla_aviso_pasa(int quien)
{
	aviso = quien;
}

void pantalla_calculando(void)
{
	t_calc = timer2_leer();
}

void pantalla_marcar_maquina(int fila, int columna)
{
	calc_maquina_us += timer2_leer() - t_calc;		// M6
	n_maquina++;
	ult_f = fila;
	ult_c = columna;
}

void pantalla_fin(void)
{
	t_fin = timer2_leer();
	calculo_us += t_fin - t_anterior;	// lo calculado por reversi8 tras la ultima jugada
	esperar_pulsacion(MODO_FIN);
}
