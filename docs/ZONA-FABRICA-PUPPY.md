# Zona de fábrica del Puppy

El firmware del Puppy guarda `websocket/url`, `websocket/cf_id`, `websocket/cf_secret`, `wifi/ota_url` y la calibración `cal/zero` en la partición NVS `nvs_fab`. El reset de 3 segundos de BOOT, el borrado por desafío de activación y la recuperación de NVS corrupta siguen llamando a `nvs_flash_erase()`. Esa llamada borra solo la partición `nvs`. No borra `nvs_fab`.

Si la tabla grabada no tiene `nvs_fab`, el Puppy arranca y usa la NVS como antes.

En el primer arranque con `nvs_fab`, el firmware copia una sola vez los valores que ya estén en la `nvs` normal. Si `cal/zero` no está en la NVS, copia una calibración válida de `0xFFF000`. Después marca la migración en `nvs_fab`. Un reset posterior no vuelve a copiar valores viejos.

La copia es aditiva. Los valores siguen en la `nvs` normal hasta el siguiente borrado de esa partición. Un firmware anterior, o una placa que todavía usa la tabla de particiones vieja, recupera esos valores previos desde la `nvs`.

Tras un reset, `Ota::GetCheckVersionUrl` lee `wifi/ota_url` primero desde `nvs_fab`. Si `nvs_fab` tiene `ota_url`, solo una respuesta de ese host puede escribir `websocket/url`, `token`, `cf_id` y `cf_secret`. Si `nvs_fab` no tiene `ota_url`, esas claves solo se escriben cuando la respuesta viene del `ota_url` efectivo (`CONFIG_OTA_URL` o `wifi/ota_url` de la `nvs`) y esa URL no es el servidor de check por defecto. Una respuesta del servidor de check por defecto nunca escribe `cf_id` ni `cf_secret`. El handshake WebSocket no envía `cf_id` ni `cf_secret` a un host distinto del `websocket/url` guardado en `nvs_fab`.

Si `nvs_fab` no está, la calibración se lee como antes: `cal/zero` válido en la `nvs`, luego un bloque válido en `0xFFF000`. Si `nvs_fab` está, el orden es `cal/zero` válido en `nvs_fab`, luego un bloque válido en `0xFFF000`, y `cal/zero` de la `nvs` solo si la migración todavía no terminó. Un blob inválido en `nvs_fab` no recupera una calibración vieja de la `nvs`.

## Tabla de particiones

`partitions/16m.csv` agrega `nvs_fab` en el hueco `0x10000`, tamaño `0x6000`. No mueve `nvs`, `ota_0`, `ota_1` ni `assets`. `ota_1` empieza en `0x410000` porque `ota_0` ocupa `0x20000` más `0x3f0000`.

| Nombre | Offset | Tamaño |
| --- | --- | --- |
| `nvs` | `0x9000` | `0x4000` |
| `otadata` | `0xd000` | `0x2000` |
| `nvs_fab` | `0x10000` | `0x6000` |
| `ota_0` | `0x20000` | `0x3f0000` |
| `ota_1` | `0x410000` | `0x3f0000` |
| `assets` | `0x800000` | `8M` |

## Plan de flasheo

No uses `erase_flash`. Un borrado completo del chip borra `nvs`, `nvs_fab` y `0xFFF000`.

Una imagen combinada escrita desde `0x0` también puede pisar `nvs` y `nvs_fab`. No grabes un `.bin` único desde `0x0` si quieres conservar esas particiones.

`idf.py flash` escribe el bootloader, la tabla de particiones, `otadata`, la app y `assets`. Revisa `flasher_args.json` antes de usarlo. Si `assets` se reescribe, se pierde la calibración de `0xFFF000`.

Una OTA de aplicación no cambia la tabla de particiones. Si el robot recibió solo una OTA, `nvs_fab` sigue sin existir hasta que grabes la tabla nueva por USB.

1. Compila el Puppy con `CONFIG_BOARD_TYPE_PUPPY` y `partitions/16m.csv`.
2. Graba la tabla de particiones en `0x8000`:

```
python -m esptool --chip esp32s3 write_flash 0x8000 build/partition_table/partition-table.bin
```

3. Averigua la ranura activa. Lee `otadata` en `0xd000` o mira el log de arranque, que nombra `ota_0` u `ota_1`.
4. Graba la app en esa ranura. `ota_0` está en `0x20000`. `ota_1` está en `0x410000`.

```
python -m esptool --chip esp32s3 write_flash 0x20000 build/rig-puppy.bin
```

Sustituye `0x20000` por `0x410000` si la ranura activa es `ota_1`. El nombre del binario de la app sale de `flasher_args.json`.

5. Graba `assets` solo si el binario de assets cambió. `assets` está en `0x800000`.
6. Deja intactas la partición `nvs` en `0x9000`, `nvs_fab` en `0x10000` si ya tiene datos, y, si no grabaste `assets`, la calibración de `0xFFF000`.

Si grabas solo la app y dejas la tabla vieja, `nvs_fab` no existe y el firmware sigue leyendo y escribiendo la NVS actual.

Tras el primer arranque con la tabla nueva, un reset de 3 segundos borra Wi-Fi y preferencias. Las claves del puente, `ota_url` y la calibración siguen en `nvs_fab`.

## Escribir `nvs_fab` por USB

Genera una imagen NVS sin valores reales en el repo. Sustituye los marcadores en una copia local de `factory.csv`:

```
key,type,encoding,value
websocket,namespace,,
url,data,string,<websocket-url>
cf_id,data,string,<cf-id>
cf_secret,data,string,<cf-secret>
wifi,namespace,,
ota_url,data,string,<ota-url>
cal,namespace,,
zero,data,hex2bin,<20-bytes-of-five-uint32>
factory,namespace,,
migrated,data,u8,1
```

`<20-bytes-of-five-uint32>` son cinco `uint32_t` little-endian, cada uno entre 200 y 2800.

```
python "$IDF_PATH/components/nvs_flash/nvs_partition_generator/nvs_partition_gen.py" generate factory.csv nvs_fab.bin 0x6000
python -m esptool --chip esp32s3 write_flash 0x10000 nvs_fab.bin
```

Escribe `migrated=1` si la imagen ya trae los valores de fábrica. Si `nvs_fab` queda vacía, el primer arranque copia lo que haya en la `nvs` normal o en `0xFFF000`.

No pongas URL, id ni secret reales en docs, commits ni pruebas.
