# ChordForge — generador y detector de acordes (VST3 / AU / Standalone)

Plugin hecho con JUCE 8 en C++. Hace dos cosas:

1. **Genera progresiones de acordes** según tono, modo y género (Pop, R&B, Trap, Lo-fi, Jazz, Reggaeton, Rock), con voice leading, bajo, humanización y 4 patrones (Sostenido, Stabs, Arpegio, Strum). Las escuchas con el sintetizador interno y las **arrastras como MIDI a tu DAW** directamente desde el piano roll.
2. **Detecta los acordes de una canción**: suelta un WAV, MP3, AIFF, FLAC u OGG sobre el plugin y te devuelve los acordes con su tiempo (0:12.4 - 0:14.8  Am7), los acordes principales y la tonalidad estimada. Con **USAR EN PROGRESIÓN** los cargas en los compases para editarlos o exportarlos como MIDI.

## Controles

| Zona | Qué hace |
|---|---|
| Género / Sonido / VOL | Plantillas de progresión, timbre del synth interno y volumen |
| Seguir DAW | Si está activo, se sincroniza con el play y el tempo del DAW |
| TONO | Tónica, modo (Mayor, Menor, Dórico, Menor armónica, Mixolidio), 4 u 8 compases |
| VOICING | Complejidad (Auto, Tríadas, Séptimas, Novenas), octava, humanizar, voice leading, voicing abierto |
| ESTILO | Patrón rítmico, bajo on/off, Guardar MIDI |
| REPRODUCCIÓN | Play interno, GENERAR (respeta los compases con LOCK) y BPM interno |
| Tarjetas de compás | Clic = escuchar el acorde · LOCK = bloquearlo · OTRO = cambiar solo ese acorde |

El plugin también **envía el MIDI** al DAW, así que puedes enrutarlo a cualquier otro instrumento y apagar el "Sonido" interno.

## Compilar en tu ordenador

Necesitas **CMake 3.22+** y un compilador:
- **Windows:** Visual Studio 2022 (con "Desarrollo para el escritorio con C++")
- **Mac:** Xcode (incluye AU para Logic / GarageBand)

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

JUCE se descarga solo la primera vez. El resultado queda en `build/ChordForge_artefacts/Release/`:
- `VST3/ChordForge.vst3` → cópialo a `C:\Program Files\Common Files\VST3` (Windows) o `~/Library/Audio/Plug-Ins/VST3` (Mac)
- `AU/ChordForge.component` (Mac) → `~/Library/Audio/Plug-Ins/Components`
- `Standalone/` → la versión que funciona sin DAW

En el DAW cárgalo como **instrumento** (FL Studio: Plugin database → Generators; Ableton: Instruments).

## Compilar sin instalar nada (GitHub)

1. Crea un repositorio en GitHub y sube esta carpeta.
2. GitHub Actions compila solo (`.github/workflows/build.yml`) para Windows y Mac.
3. En la pestaña **Actions** → el último build → descarga `ChordForge-Windows` o `ChordForge-macOS`.

En Mac, como el plugin no está firmado, la primera vez puede que tengas que ejecutar:
`xattr -cr ~/Library/Audio/Plug-Ins/VST3/ChordForge.vst3`

## Prueba del detector

```bash
cmake -B build -DCHORDFORGE_TESTS=ON
cmake --build build --target DetectorTest
./build/DetectorTest_artefacts/Release/DetectorTest
```
Sintetiza tres progresiones (pop, menor y jazz con séptimas) y comprueba que se detectan bien.

## Cómo funciona la detección

Audio → mono a 11 kHz → FFT (4096) con picos espectrales → cromagrama (12 notas) + croma de bajos → comparación con plantillas (mayor, menor, 7, maj7, m7, dim, sus4) → suavizado con Viterbi para evitar saltos → tonalidad con perfiles de Krumhansl.

Funciona muy bien con material armónico claro (piano, guitarra, pads). En mezclas muy cargadas de batería o con voces dominantes es menos preciso. Mejoras posibles: separar primero la parte armónica (HPSS), detectar el tempo para alinear con los compases, o añadir más tipos de acordes.

## Archivos

- `Source/MusicTheory.*` — escalas, nombres de acordes, plantillas por género y voice leading
- `Source/ChordDetector.*` — análisis de audio
- `Source/SimpleSynth.h` — sintetizador interno (80s Synth, Pad, Piano eléctrico)
- `Source/PluginProcessor.*` — parámetros, reproducción sincronizada, salida MIDI, exportación .mid
- `Source/PluginEditor.*` — interfaz, arrastrar/soltar
