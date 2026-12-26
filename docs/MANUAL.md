# Manual de usuario

## Capturar
Pulsa CAPTURE y reproduce la voz en el DAW; pulsa STOP (o se detiene al llegar a TAKE s).
- Barras inferiores: palabras detectadas por silencios. Marcas superiores: transitorios (independientes).
- Clic en una palabra: la selecciona. Clic fuera (o Mayús+clic): selecciona WORD ms desde ese punto. Arrastrar: selección manual.
- AUTO WORDS repite el análisis. UNDO/REDO deshacen cambios de selección. CLEAR borra la toma.

## Escuchar
PLAY WORD reproduce la selección; PREVIEW la reproduce con el stutter. Ambos pasan por los efectos.

## Stutter en vivo
Activa STUTTER ON (automatizable). La primera porción suena original y después se repite REPEATS veces.
Con INF se repite hasta que desactives STUTTER ON. Si el DAW está reproduciendo, entra en la siguiente división de RATE.

## Exportar
EXPORT AUDIO ofrece palabra, stutter, toma completa o toma procesada con efectos, en 16/24/32 bit y 44.1/48/96 kHz.
DRAG TO DAW: arrastra el botón hasta la playlist (usa el stutter procesado).

## Presets
PRESETS → de fábrica, de usuario, guardar, cargar y borrar (a la papelera). RESET vuelve a Clean Vocal.
El indicador rojo a la derecha marca que actuó el limitador; clic para apagarlo.

# Parámetros
| Parámetro | Rango | Función |
|---|---|---|
| Stutter, Bypass | on/off | Activa el efecto / lo omite |
| Repeats | 1–16, INF | Número de repeticiones |
| Rate | 1/2–1/64, 1/4T–1/32T | Duración de cada repetición según el tempo |
| Fade In | 0–100 % | Entrada de cada repetición (máx. media repetición) |
| Pan | L–R | Posición de las repeticiones |
| Reverse, Random, Gate | on/off | Invertir, trozos al azar, cortar la segunda mitad |
| Ping Pong, Multi Repeat | on/off | Alternar izquierda/derecha, acelerar repeticiones |
| Humanize, Swing, Probability | 0–100 % | Variación, desplazamiento rítmico, probabilidad del ciclo |
| Dry/Wet | 0–100 % | Mezcla del stutter en vivo |
| Gain / Output | -24..+24 / -60..+12 dB | Entrada / salida |
| Word ms / Take s | 30–2000 ms / 1–30 s | Selección por clic / máximo de captura |
| Chorus: Depth, Mix, Rate, Width | | Retardo modulado; Width separa las fases L/R |
| Phone: Tone, Mix, Freq, Reso, Drive | | Banda telefónica con saturación |
| Backverb: Size, Mix, Decay, Pre-Delay | 0.1–1.5 s | Reverb invertida. Añade latencia Size + Pre-Delay, compensada por el DAW |

Evita automatizar Size, Pre-Delay o activar Backverb a mitad de una mezcla: cambia la latencia.
