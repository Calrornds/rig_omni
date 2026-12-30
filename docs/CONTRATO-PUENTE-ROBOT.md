# Contrato puente robot

Este contrato es el mismo en el firmware y en el puente. No hay campos, tipos ni valores fuera de los de esta página.

El firmware no usa `tts`, `stt`, `llm`, `mcp`, `system`, `alert` ni `custom` para decir quién habla.

## Firmware al puente: palabra de activación

`Protocol::SendWakeWordDetected` en `main/protocols/protocol.cc` manda este mensaje cuando `CONFIG_SEND_WAKE_WORD_DATA` está activo. La forma es la concatenación actual, sin campos de más:

```
{"session_id":"<session_id>","type":"listen","state":"detect","text":"<wake_word>"}
```

Los nombres de los asistentes son «Groki» (Grok) y «Gemi» (Gemini). El campo `text` de cada comando Multinet, y por tanto el `<wake_word>` de este JSON, coincidencia exacta incluida la mayúscula, es la pronunciación en inglés: `Groki` y `Yemi`. No se usa `Gemi` como texto de Multinet. El modelo EN solo cubre en/cn y, en inglés, «Gemi» suena «Jemi». «Yemi» da la pronunciación correcta.

- `Groki` hace que el puente enrute a Groki (Grok) y, con la sesión abierta, envíe el mensaje de quién habla con `speaker` igual a `grok`.
- `Yemi` hace que el puente enrute a Gemi (Gemini) y, con la sesión abierta, envíe el mensaje de quién habla con `speaker` igual a `gemini`.

Cualquier otro `text` no cambia el ruteo por palabra de activación. El ruteo usa este JSON, no el STT del audio de la palabra. Con `SEND_WAKE_WORD_DATA` el firmware también puede mandar ese audio en binario. En la misma detección puede ir el abort ya existente `{"session_id":"...","type":"abort","reason":"wake_word_detected"}`. No se altera y no se le agregan campos.

## Puente al firmware: quién habla

Tipo nuevo. Forma:

```
{"session_id":"<session_id>","type":"speaker","speaker":"<valor>"}
```

Cuando `speaker` es `bot`, y solo entonces, se agrega `accent` con un color `#RRGGBB` (numeral y seis dígitos hexadecimales, mayúsculas o minúsculas):

```
{"session_id":"<session_id>","type":"speaker","speaker":"bot","accent":"#RRGGBB"}
```

Valores de `speaker`, exactos, en minúsculas: `grok`, `gemini`, `claude`, `bot`, `nemo`, `chief`, `linxis-jr`, `junior`.

`session_id` es el de la sesión WebSocket ya abierta, el mismo que en los demás mensajes. El firmware puede ignorarlo al aplicar la paleta. Si `speaker` es `bot` y `accent` falta o no es `#` más seis hex, el firmware ignora el mensaje y deja la paleta anterior.

Ningún otro campo forma parte del contrato. El puente no manda los hex de las paletas fijas. Solo manda `accent` cuando `speaker` es `bot`. El firmware aplica estas paletas en los ojos y la cara de EmoteDisplay sobre el GC9A01. Los colores se distinguen entre sí.

- `grok`: única cara negra `#000000`. En `neutral` dibuja dos glyphs blancos del logo de Grok. En `happy` dibuja el glyph feliz v7, blanco `#FFFFFF` sobre negro, con la misma escala y los mismos centros `(76, 120)` y `(164, 120)`. El resto de emociones son las del Puppy original sobre fondo negro.
- `gemini`: degradado vertical `#3B1278` → `#D92B8A`. Lleva todas las emociones con ojos anime, y conserva los accesorios de cada emoción.
- `nemo`: fondo turquesa `#12BFA8` y ojos blancos `#FFFFFF`. Lleva todas las emociones del Puppy.
- `claude`: fondo terracota `#D97757` y ojos blancos. Lleva las 21 emociones del Puppy: asterisco en las 13 de ojo abierto y arcos, lentes y accesorios de Original en `happy`, `laughing`, `confident`, `delicious`, `kiss`, `relaxed`, `sleepy` y `cool`.
- `chief`: fondo azul `#2B72F6` y ojos blancos `#FFFFFF`. Solo `listen`, `thinking` y `neutral`. En RIG-Puppy lleva las emociones del Puppy que tienen EAF, incluida `sleepy`.
- `linxis-jr` y `junior`: fondo naranja `#F59B1A` y ojos blancos `#FFFFFF`. Solo `listen`, `thinking` y `neutral`. En RIG-Puppy llevan las emociones del Puppy que tienen EAF, incluida `sleepy`.
- `bot`: fondo sólido del `accent` y ojos blancos `#FFFFFF`. Solo `listen`, `thinking` y `neutral`. En RIG-Puppy lleva las emociones del Puppy que tienen EAF, incluida `sleepy`.

El robot no tiene LEDs RGB. El láser solo prende y apaga. Ni el láser ni un LED se usan para este color.

## Sesión permanente y llamada

No se reutilizan `tts`, `stt`, `llm`, `mcp`, `system`, `alert`, `custom` ni `speaker` para la llamada ni para el keepalive. El audio sigue el encuadre binario y los `audio_params` que ya existen (Opus, 16 kHz, mono, 60 ms; versiones 1, 2 y 3): un paquete Opus de 60 ms por mensaje binario.

Con red y en estado Idle, el firmware abre el WebSocket al puente con el `OpenAudioChannel` que ya existe (mismas cabeceras y mismo `hello`) y lo mantiene abierto en Idle. Si el canal se cierra o falla estando en Idle, reintenta con espera creciente de 5 s hasta un máximo de 60 s. En Idle con el canal abierto el firmware no envía audio del micrófono. La palabra de activación sigue funcionando como hoy y usa el canal ya abierto.

Mientras la sesión está abierta, el puente envía cada 30 s:

```
{"session_id":"<session_id>","type":"keepalive"}
```

El firmware lo acepta sin advertencia, no cambia el estado ni la pantalla, y solo cuenta como dato entrante (el tope de 120 s sin datos de `Protocol::IsTimeout` no se alcanza).

Tipo `call`, campo `state` con exactamente `start` o `stop`:

```
{"session_id":"<session_id>","type":"call","state":"start"}
{"session_id":"<session_id>","type":"call","state":"stop"}
```

- `start`: si el firmware está en Idle o Listening, entra en llamada: modo de escucha `auto` (`kListeningModeAutoStop`), estado Listening y envío del micrófono como Opus por el canal (el `{"session_id":"…","type":"listen","state":"start","mode":"auto"}` que ya manda `Protocol::SendStartListening` sigue igual). En Speaking, lo aplica al terminar de hablar.
- Durante la llamada, la voz de Carlos llega con los mensajes `tts` que ya existen: `{"session_id":"…","type":"tts","state":"start"}`, los paquetes Opus, y `{"session_id":"…","type":"tts","state":"stop"}`. Al `stop` el firmware vuelve a Listening (sigue en llamada). Es por turnos: no hay cancelación de eco en este corte.
- `stop`: el firmware sale de la llamada, deja de enviar micrófono y vuelve a Idle sin cerrar el canal.
- Un `call` con `state` distinto de `start` o `stop`, o sin `state`, se ignora.
- Si el canal se cierra, la llamada termina en los dos lados.

El firmware no manda mensajes nuevos para la llamada. El micrófono va en binario como hoy.

## Puppy: self.dog.move y self.dog.Reset

Estas tools ya existen en la placa Puppy. No agregan campos al WebSocket.

`self.dog.move` tiene los argumentos `dog_vx`, `dog_vyaw` y `time`. `dog_vx` y `dog_vyaw` van de -100 a 100. `time` va de 0 a 10000 milisegundos. La tool responde `true` en cuanto fija la velocidad. No espera `time` milisegundos.

La marcha usa `vx = 2.2 * dog_vx` truncado a entero y `vyaw = -2.8 * dog_vyaw` truncado a entero. `control_mode` queda en 0 y `motor_speed` queda en 0.

Si `time` es mayor que 0 y `dog_vx` o `dog_vyaw` no es 0, el robot marcha con esa velocidad. Al cumplirse `time` milisegundos, `vx` y `vyaw` vuelven a 0.

Si `time` es 0 y `dog_vx` o `dog_vyaw` no es 0, el robot sigue marchando hasta un DETENER, un `self.dog.Reset` o un `self.dog.move` nuevo.

Una llamada nueva sustituye la velocidad y el plazo en el momento. El plazo anterior no vuelve a poner `vx` y `vyaw` en 0 ni pisa la velocidad nueva.

DETENER es `self.dog.move` con `dog_vx` 0 y `dog_vyaw` 0. Vale cualquier `time`, incluido 0. `vx` y `vyaw` pasan a 0 en ese momento y el plazo anterior queda cancelado.

`self.dog.Reset` no tiene argumentos. Antes de la pose de reset cancela el movimiento en curso. `vx` y `vyaw` pasan a 0 y no queda plazo pendiente. Después usa `Clear_State(2)` y espera 1000 ms. No espera el `time` de un `self.dog.move` anterior.

## Puppy: self.screen.set_eye_color

Tool MCP nueva, solo en la placa Puppy, registrada en `InitializeTools()` y fuera del grupo `user_only`.

- Nombre: `self.screen.set_eye_color`.
- Argumento: `color` (string, obligatorio). Forma exacta `#RRGGBB`: numeral y seis dígitos hexadecimales, mayúsculas o minúsculas.
- Efecto: los ojos y la cara de EmoteDisplay se pintan con fondo sólido de ese color y ojos blancos `#FFFFFF`, con la misma paleta que `speaker` `bot`. El color queda hasta el próximo mensaje `speaker` válido, que aplica la paleta de su asistente, o hasta reiniciar.
- Resultado exitoso: `true`.
- Si `color` no tiene la forma `#RRGGBB`, o no viene, la tool falla con el mensaje `Invalid color` y la paleta no cambia.
- La expresión no usa esta tool. Sigue el mensaje `{"session_id":"<uuid>","type":"llm","emotion":"<nombre>"}`.

Ningún otro argumento ni valor forma parte de esta tool. El robot no usa LEDs ni el láser para este color.

## Puppy: mando Xbox por BLE

Estas dos tools existen solo en la placa Puppy, en `InitializeTools()`, fuera de `user_only`. No tienen argumentos. Ningún otro argumento ni tool de mando forma parte de este contrato.

El stick y los botones usan los nombres del layout estándar de Xbox. El firmware traduce el reporte HID del mando a esos botones.

- Stick izquierdo: moverse, con zona muerta del 12 % y recorte a -100..100. Arriba es `dog_vx` positivo. A la izquierda es `dog_vyaw` positivo. El firmware aplica `vx = 2.2 * dog_vx` y `vyaw = -2.8 * dog_vyaw`, truncados a entero, sin bloquear, con `control_mode` 0, `motor_speed` 0 y `Action_ID` 0 al empezar a moverse. Con el stick en la zona muerta, `vx` y `vyaw` quedan en 0.
- A es `self.dog.Wave`. B es `self.dog.Sit`. X es `self.dog.Hug`. Y es `self.dog.Stretch`. LB es `self.dog.Shaking`. RB es `self.dog.Reset`. En el firmware, el `Action_ID` de esa acción, con `vx` y `vyaw` en 0. Reset usa `Clear_State(2)`. Se aplica al presionar, una sola vez si se mantiene.
- RT con más de la mitad del recorrido prende el láser. Por debajo de la mitad lo apaga. Es `self.laser.control` con `mode` 1 y 0.
- Menú es DETENER: `vx` y `vyaw` en 0, lo mismo que `self.dog.move` con 0 y 0.
- El stick derecho y el resto de botones no hacen nada en este corte.

`self.gamepad.pair` busca durante 30 s un mando que anuncie el servicio HID 0x1812, se conecta, se vincula con LE Secure Connections Just Works y guarda el bond. Resultado: el texto `paired` seguido del nombre del mando. Errores, con `message` y nada más: `No gamepad found` si no aparece ninguno en 30 s, `Unsupported gamepad` si el Vendor ID del PnP ID no es 0x045E, y `BLE remote active` si `self.ble.remote_control` está prendido.

`self.gamepad.forget` desconecta el mando, borra su bond y apaga la búsqueda en segundo plano. Resultado: `true`.

Con un mando vinculado y desconectado, el robot busca en segundo plano solo ese mando y se reconecta al prenderlo. Sin bond no busca. Al desconectarse el mando, `vx` y `vyaw` pasan a 0 y el láser se apaga si lo había prendido el mando. Mientras `self.ble.remote_control` está prendido, el mando se desconecta y no se busca. Al apagar ese modo, la búsqueda sigue.

## BluFi: URL de OTA

El celular envía la URL de check OTA como datos personalizados de BluFi. El evento es `ESP_BLUFI_EVENT_RECV_CUSTOM_DATA`. El cuerpo es la URL en UTF-8, sin JSON y sin otros campos. El formato es el mismo que envía CAL-1037.

Una URL válida cumple todo esto:

- Empieza por `https://`.
- No tiene espacios.
- Mide como máximo 200 caracteres.
- La ruta es `/xiaolu/ota` o `/xiaolu/ota/`.
- El host es una IPv4 de cuatro enteros de 0 a 255, o un nombre de 1 a 253 caracteres con letras, dígitos, puntos y guiones.
- El host coincide, sin distinguir mayúsculas, con el host de `CONFIG_OTA_URL`, o con el host de `CONFIG_WEBSOCKET_URL`, o con el host de NVS `websocket.url`. Si `CONFIG_OTA_URL` está vacío, el host de OTA de región del firmware cuenta como `CONFIG_OTA_URL`. NVS `wifi.ota_url` no entra en esa lista.
- No trae query, fragmento, usuario, puerto ni otro esquema.

Si la ruta es `/xiaolu/ota`, el firmware agrega la barra final al guardar.

Si la URL es válida, el firmware la escribe en NVS en el namespace `wifi` y la clave `ota_url`. `Ota::GetCheckVersionUrl` ya lee esa clave. Este evento no escribe `websocket.url`, `token`, `cf_id`, `cf_secret` ni cambia `CONFIG_WEBSOCKET_URL`.

Si el payload está vacío o la URL no es válida, el firmware no escribe `ota_url` y no la borra. El valor anterior sigue igual.

Ejemplos que se aceptan, cuando ese host está en la lista de arriba: `https://192.0.2.10/xiaolu/ota/`, `https://robot.example.test/xiaolu/ota/` y `https://192.0.2.10/xiaolu/ota` (se guarda con la barra final). Se rechazan el vacío, `http://192.0.2.10/xiaolu/ota/`, `javascript:alert(1)`, `https://999.1.1.1/xiaolu/ota/`, un valor con espacios, uno de 201 caracteres o más, una ruta distinta de `/xiaolu/ota` o `/xiaolu/ota/`, y un host HTTPS bien formado que no esté en esa lista.

## CONTRATO PUENTE–FIRMWARE PANTALLITA

Este contrato es el mismo en el firmware de Groki y en el puente. No hay campos, tipos ni valores fuera de los de esta sección.

- Transporte: el MCP JSON-RPC que ya existe entre el puente y el firmware, dentro de los mensajes `type: mcp` del WebSocket del robot. El puente llama `tools/call` con `{"name":"<tool>","arguments":{...}}`. `tools/list` es la fuente en tiempo de ejecución: el puente solo llama una tool de este contrato si el firmware la anunció. Las tools nuevas no son `user_only`.
- Pantalla: 240×240, origen arriba a la izquierda, coordenadas enteras. Colores como texto `#RRGGBB`.
- Tools, solo en la placa Puppy, registradas en `InitializeTools()`:
  - `self.screen.canvas_show`: argumentos `ops` (string, obligatorio). Reemplaza todo el dibujo del lienzo por los comandos de `ops` y lo muestra encima de la cara, sin ocultarse solo, hasta `canvas_close`, `game_start` o una salida limpia. Si había un juego en curso, lo termina y muestra el lienzo.
  - `self.screen.canvas_close`: sin argumentos. Cierra el lienzo o el juego y vuelve a la cara normal. Si no había nada abierto, responde igual con `modo` `cara`.
  - `self.screen.game_start`: argumento `juego` (string, obligatorio; único valor `esquivar`). Abre el minijuego en la pantallita. Si ya estaba abierto, lo reinicia.
  - `self.screen.game_control`: argumento `accion` (string, obligatorio; uno de `izquierda`, `derecha`, `saltar`, `pausa`, `seguir`). Sin juego en curso responde error y no cambia la pantalla.
  - `self.screen.game_stop`: sin argumentos. Termina el juego y vuelve a la cara normal. Si no había juego, responde igual con `modo` `cara`.
  - `self.screen.canvas_status`: sin argumentos.
- Gramática de `ops`: comandos separados por `;`, campos separados por `,`, sin espacios obligatorios. Comandos:
  - `clear,#RRGGBB`
  - `pixel,x,y,#RRGGBB`
  - `line,x1,y1,x2,y2,#RRGGBB`
  - `rect,x,y,w,h,#RRGGBB` (relleno)
  - `circle,cx,cy,r,#RRGGBB` (relleno)
  - `text,x,y,#RRGGBB,texto` (ASCII imprimible de 0x20 a 0x7E, sin `,` ni `;`, máximo 24 caracteres)
  Las coordenadas van de 0 a 239 y los tamaños `w`, `h` y `r` de 1 a 240. Una figura que se sale de la pantalla se recorta.
- Límites: `ops` mide como máximo 2048 caracteres y trae como máximo 48 comandos. Un `tools/call` de este contrato mide como máximo 4096 bytes. No se mandan cuadros RGB565 completos por MCP.
- Errores: falta un argumento obligatorio, `ops` pasa un límite, un comando es desconocido, un campo sobra o falta, una coordenada o un color es inválido, `juego` no es `esquivar` o `accion` no está en la lista: la tool responde error y la pantalla no cambia.
- Resultado correcto, como texto JSON: `canvas_show` devuelve `{"ok":true,"comandos":<n>}`; `canvas_close` y `game_stop` devuelven `{"ok":true,"modo":"cara"}`; `game_start` devuelve `{"ok":true,"juego":"esquivar","modo":"juego"}`; `game_control` devuelve `{"ok":true,"accion":"<accion>"}`; `canvas_status` devuelve `{"modo":"cara"|"lienzo"|"juego","juego":"esquivar"|null,"puntaje":<entero>,"vidas":<entero>,"pausado":<bool>,"ultimo":"ninguno"|"salto"|"choque"|"fin"}`. La sección CONTRATO PUENTE–FIRMWARE PANTALLITA AMPLIADO agrega el modo `piezas` y los campos `sesion`, `hz` y `n`.
- Control físico, solo mientras `modo` es `juego`: `roll` del IMU mueve al personaje a izquierda o derecha (zona muerta de 8 grados, proporcional hasta 30 grados), y un pico de la magnitud de `accel_x`, `accel_y` y `accel_z` por encima de `kPantallitaTapAccelThreshold`, con antirrebote de 300 ms (golpecito en la cabeza), hace saltar. El botón BOOT no cambia. Fuera del juego el IMU sigue igual que hoy.
- El minijuego `esquivar` tiene un personaje abajo que se mueve a izquierda y derecha, obstáculos que caen desde arriba cada vez más rápido, 3 vidas y puntaje por obstáculo esquivado. `pausa` congela el juego y `seguir` lo continúa. Al quedarse sin vidas muestra el puntaje 3 segundos y vuelve a la cara normal.
- Salida limpia a la cara normal: `canvas_close`, `game_stop`, el fin del juego por quedarse sin vidas (tras mostrar el puntaje 3 segundos), 120 segundos sin comandos nuevos en modo `lienzo`, o la pérdida de la conexión con el puente. Al volver, se muestra la cara que correspondía.
- El lienzo usa un búfer RGB565 de 240×240 en PSRAM y un objeto de imagen propio de `EmoteDisplay`, distinto del objeto de vista previa. No usa `SetPreviewImage` ni el temporizador de 5 segundos de `SetPreviewRgb565`. El búfer se libera al cerrar.

## CONTRATO PUENTE–FIRMWARE PANTALLITA AMPLIADO

Este contrato es el mismo en el firmware de Groki y en el puente. No hay campos, tipos ni valores fuera de los de esta sección.

- Alcance: amplía el CONTRATO PUENTE–FIRMWARE PANTALLITA ya documentado en `docs/CONTRATO-PUENTE-ROBOT.md`. Todo lo de ese contrato sigue igual (tools `self.screen.canvas_show`, `self.screen.canvas_close`, `self.screen.game_start`, `self.screen.game_control`, `self.screen.game_stop` y `self.screen.canvas_status`, gramática de `ops`, límites, `esquivar` y salida limpia), salvo lo que esta sección cambia de forma explícita. No hay tools, argumentos, campos, tipos ni valores fuera de los dos contratos.
- Transporte: el mismo MCP JSON-RPC entre el puente y el firmware, dentro de los mensajes `type: mcp` del WebSocket del robot. El firmware no manda mensajes MCP por su cuenta: el puente obtiene el IMU leyendo una tool. `tools/list` es la fuente en tiempo de ejecución: el puente solo llama una tool de este contrato si el firmware la anunció. Las tools nuevas no son `user_only`.
- Pantalla: 240×240, origen arriba a la izquierda, coordenadas enteras. La pantallita no es táctil.
- Tools nuevas, solo en la placa de Groki:
  - `self.screen.session_start`: argumento `hz` (integer, opcional, por defecto 5, de 5 a 10). Abre una sesión interactiva de pantallita: desde ese momento el firmware registra `roll`, `pitch` y los golpecitos para el puente. No cambia la pantalla. Si ya había sesión, cambia `hz` y reinicia los contadores de la sesión. Devuelve `{"ok":true,"sesion":true,"hz":<hz>}`.
  - `self.screen.session_stop`: sin argumentos. Cierra la sesión interactiva, deja de registrar el IMU para el puente, cierra el lienzo, las fichas o el juego y vuelve a la cara normal. Si no había sesión, responde igual. Devuelve `{"ok":true,"sesion":false,"modo":"cara"}`.
  - `self.screen.imu_read`: sin argumentos. Solo con sesión abierta; sin sesión responde error y no cambia nada. Devuelve la última lectura y consume los eventos acumulados desde la lectura anterior.
  - `self.screen.canvas_photo`: sin argumentos. Toma una foto con la cámara de Groki (RGB565 de 240×240) y la copia directo al búfer del lienzo en PSRAM, sin mandar píxeles por MCP. La muestra como lienzo y la guarda como imagen fuente de las fichas. Si había un juego en curso, lo termina. Si la cámara no está disponible o la captura falla, responde error y la pantalla no cambia. Devuelve `{"ok":true,"modo":"lienzo","fuente":"foto"}`.
  - `self.screen.tiles_show`: argumentos `n` (integer, obligatorio, de 2 a 4) y `orden` (string, obligatorio). Dibuja en el lienzo la imagen fuente partida en una cuadrícula `n`×`n` de fichas cuadradas, reordenadas según `orden`, y la muestra. No recibe píxeles. Devuelve `{"ok":true,"modo":"piezas","n":<n>}`.
- Imagen fuente de las fichas: la última imagen completa que dejaron en el lienzo `canvas_photo` o `canvas_show`. El primer `tiles_show` después de esa imagen la copia a un búfer fuente propio en PSRAM; los `tiles_show` siguientes reordenan ese búfer fuente, no lo que ya está en pantalla. `canvas_photo` o `canvas_show` reemplazan la imagen fuente. Sin imagen fuente, `tiles_show` responde error y la pantalla no cambia. Una imagen del puente que no sea la foto de la cámara llega solo como `ops` de `canvas_show`, con los límites de `ops` ya existentes.
- `orden`: `n`×`n` enteros separados por comas, sin espacios, cada uno de 0 a `n`×`n`−1 y sin repetidos. La posición en la lista es la celda, por filas desde arriba a la izquierda. El valor es la ficha de origen: la ficha `k` es el bloque de la imagen fuente en la fila `k` div `n` y la columna `k` mod `n`. El valor `n`×`n`−1 es el hueco y se pinta con el fondo `#000000`. Ejemplo para 3×3 con el hueco al final: `0,1,2,3,4,5,6,7,8`.
- Resultado de `imu_read`, como texto JSON: `{"ok":true,"seq":<entero>,"roll":<número>,"pitch":<número>,"golpe":<bool>,"golpes":<entero>,"dir":"ninguna"|"izquierda"|"derecha"|"adelante"|"atras","modo":"cara"|"lienzo"|"piezas"|"juego"}`.
  - `seq` empieza en 0 al abrir la sesión y sube 1 en cada lectura.
  - `roll` y `pitch` en grados, con un decimal, tal como los entrega el IMU.
  - `golpe` es `true` si hubo al menos un golpecito desde la lectura anterior; `golpes` es cuántos hubo. Un golpecito es un pico de la magnitud de `accel_x`, `accel_y` y `accel_z` por encima de `kPantallitaTapAccelThreshold`, con antirrebote de 300 ms.
  - `dir` es la inclinación en 4 direcciones con zona muerta de 8 grados: `ninguna` si `roll` y `pitch` están dentro de la zona muerta; si no, el eje de mayor valor absoluto. En `roll`, negativo es `izquierda` y positivo es `derecha`, igual que en `esquivar`. En `pitch`, positivo es `adelante` y negativo es `atras`.
- Tasa: el puente llama `imu_read` como máximo `hz` veces por segundo, nunca más de 10 Hz. El firmware muestrea el IMU en su lectura periódica ya existente y no agrega tareas ni envíos propios.
- `canvas_status`: mantiene sus campos y agrega `"sesion":<bool>`, `"hz":<entero>` (0 sin sesión) y `"n":<entero>|null` (el `n` de la cuadrícula en modo `piezas`, si no `null`). Su campo `modo` puede valer además `"piezas"`.
- `canvas_close` también cierra las fichas y vuelve a la cara normal, y no cierra la sesión interactiva. `canvas_show` y `game_start` reemplazan las fichas.
- Errores: falta un argumento obligatorio, `hz` fuera de 5 a 10 o no entero, `n` fuera de 2 a 4 o no entero, `orden` con formato inválido, cantidad distinta de `n`×`n`, valores repetidos o fuera de rango, `imu_read` sin sesión, cámara no disponible, fallo de captura o falta de imagen fuente: la tool responde error y la pantalla no cambia.
- Salida limpia a la cara normal: además de las salidas del contrato anterior, `session_stop`, y 120 segundos sin `imu_read` ni otros comandos de este contrato con sesión abierta (la sesión también se cierra). La pérdida de la conexión con el puente cierra la sesión, el lienzo, las fichas y el juego. Al volver, se muestra la cara que correspondía.
- El botón BOOT no cambia. Fuera de una sesión interactiva y fuera de `esquivar`, el IMU sigue igual que hoy.
- Memoria: los búferes de lienzo y de imagen fuente están en PSRAM y se liberan al volver a la cara normal.
