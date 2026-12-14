/*********************************************************************************************
* Fichero:		reversi8_arm.asm
* Autor:		Sergio Benedi 873042, Pablo Gimeno 960280
* Descrip:		version en ensamblador ARM de patron_volteo()
*				(misma estructura que el C original, cumpliendo ATPCS)
* Version:	3.0
*********************************************************************************************/

.text
.arm

/*******************************************************************************************
* Constantes (mismos valores que en reversi8_2026.c)
*******************************************************************************************/
.equ DIM,				8
.equ NO_HAY_MODELO,		0
.equ MODELO_ENCONTRADO,	1

/* color_ficha que llama patron_volteo_arm: la version Thumb, la mas eficiente en la P1
   (el enlazador pone el veneer ARM->Thumb en el bl) */
#define COLOR_FICHA color_ficha_thumb

/*******************************************************************************************
* NOTA: en arm-none-eabi-gcc "char" es SIN signo. Un indice negativo (p.ej. FA = 0 + (-1))
* queda como 0xFF, por eso basta una comparacion sin signo (< DIM) para cubrir
* tambien la condicion ">= 0", y tras cada suma hay que truncar a 8 bits (and #0xFF).
*******************************************************************************************/

/*******************************************************************************************
* Codigo C original (la version ARM, ademas, exige longitud > 0 al final: si la ficha de al lado ya
* es del color, no hay nada que voltear y no es un patron; sin eso se marcaban como validas las casillas
* pegadas a una ficha propia, ver MEMORIA_NOTAS.md 2026-12-14):
*
* int patron_volteo(char tablero[][DIM], int *longitud, char FA, char CA, char SF, char SC, char color)
* {
*     int es_posicion_correcta;
*     char casilla;
*
*     FA = FA + SF;
*     CA = CA + SC;
*     casilla = color_ficha(tablero, FA, CA, &es_posicion_correcta);
*     while ((es_posicion_correcta == 1) && (casilla != color))
*     {
*         FA = FA + SF;
*         CA = CA + SC;
*         *longitud = *longitud + 1;
*         casilla = color_ficha(tablero, FA, CA, &es_posicion_correcta);
*     }
*     if ((es_posicion_correcta == 1) && (casilla == color))
*         return MODELO_ENCONTRADO;
*     else
*         return NO_HAY_MODELO;
* }
*
* Entrada:	r0 = tablero
* 			r1 = longitud (puntero)
* 			r2 = FA
* 			r3 = CA
* 			[fp, #4]	SF		(5o parametro, en pila del llamador)
* 			[fp, #8]	SC		(6o parametro)
* 			[fp, #12]	color	(7o parametro)
* Salida:	r0 = MODELO_ENCONTRADO / NO_HAY_MODELO
*
* Uso de registros (r4-r10 porque sobreviven a la llamada a color_ficha):
* 	r4 = tablero	r5 = longitud	r6 = FA		r7 = CA
* 	r8 = SF			r9 = SC			r10 = color	r0 = casilla (valor devuelto)
*
* Marco de pila:
* 	[fp]			pc
* 	[fp, #-4]		lr
* 	[fp, #-8]		sp (ip)
* 	[fp, #-12]		fp anterior
* 	[fp, #-16]		r10
* 	...
* 	[fp, #-40]		r4
* 	[fp, #-44] = [sp]	es_posicion_correcta: va en pila porque se pasa su direccion a color_ficha
*******************************************************************************************/
.global patron_volteo_arm
.extern COLOR_FICHA
patron_volteo_arm:
		mov		ip, sp
		stmdb	sp!, {r4-r10, fp, ip, lr, pc}
		sub		fp, ip, #4
		sub		sp, sp, #4				/* int es_posicion_correcta -> [sp] */

		mov		r4, r0					/* r4 = tablero */
		mov		r5, r1					/* r5 = longitud */
		ldrb	r8, [fp, #4]			/* r8 = SF */
		ldrb	r9, [fp, #8]			/* r9 = SC */
		ldrb	r10, [fp, #12]			/* r10 = color */

		add		r6, r2, r8
		and		r6, r6, #0xFF			/* FA es char: truncar a 8 bits */
		add		r7, r3, r9
		and		r7, r7, #0xFF
		mov		r0, r4
		mov		r1, r6
		mov		r2, r7
		mov		r3, sp
		bl		COLOR_FICHA

pv_while:
		ldr		r1, [sp]
		cmp		r1, #1
		bne		pv_fin_while
		cmp		r0, r10
		beq		pv_fin_while

		add		r6, r6, r8
		and		r6, r6, #0xFF
		add		r7, r7, r9
		and		r7, r7, #0xFF
		ldr		r1, [r5]
		add		r1, r1, #1
		str		r1, [r5]
		mov		r0, r4
		mov		r1, r6
		mov		r2, r7
		mov		r3, sp
		bl		COLOR_FICHA
		b		pv_while

pv_fin_while:
		ldr		r1, [sp]
		cmp		r1, #1
		cmpeq	r0, r10
		movne	r0, #NO_HAY_MODELO
		bne		pv_salir
		ldr		r1, [r5]				/* tiene que haber al menos una ficha contraria entre medias */
		cmp		r1, #0
		movgt	r0, #MODELO_ENCONTRADO
		movle	r0, #NO_HAY_MODELO
pv_salir:
		ldmdb	fp, {r4-r10, fp, sp, pc}

.end
