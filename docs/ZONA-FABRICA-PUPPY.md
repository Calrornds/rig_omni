# Zona de fábrica del Puppy

El firmware del Puppy guarda `websocket/url`, `websocket/cf_id`, `websocket/cf_secret` y la calibración `cal/zero` en la partición NVS `nvs_fab`. El reset de 3 segundos de BOOT, el borrado por desafío de activación y la recuperación de NVS corrupta siguen llamando a `nvs_flash_erase()`. Esa llamada borra solo la partición `nvs`. No borra `nvs_fab`.

Si la tabla grabada no tiene `nvs_fab`, el Puppy arranca y usa la NVS como antes.

En el primer arranque con `nvs_fab`, el firmware copia una sola vez los valores que ya estén en la `nvs` normal. Si `cal/zero` no está en la NVS, copia una calibración válida de `0xFFF000`. Después marca la migración en `nvs_fab`. Un reset posterior no vuelve a copiar valores viejos.

## Tabla de particiones

`partitions/16m.csv` agrega `nvs_fab` en el hueco `0x10000`, tamaño `0x6000`. No mueve `nvs`, `ota_0`, `ota_1` ni `assets`.

| Nombre | Offset | Tamaño |
| --- | --- | --- |
| `nvs` | `0x9000` | `0x4000` |
| `nvs_fab` | `0x10000` | `0x6000` |
| `ota_0` | `0x20000` | `0x3f0000` |
| `ota_1` | `0x3f0000` | `0x3f0000` |
| `assets` | `0x800000` | `8M` |

## Plan de flasheo

No uses `erase_flash`. Un borrado completo del chip borra `nvs`, `nvs_fab` y `0xFFF000`.

1. Compila el Puppy con `CONFIG_BOARD_TYPE_PUPPY` y `partitions/16m.csv`.
2. Graba la tabla de particiones en `0x8000`.
3. Graba la app en la ranura OTA que ya usa el robot. Las direcciones de `ota_0` y `ota_1` no cambian.
4. Graba `assets` solo si el binario de assets cambió. `0xFFF000` está en el último sector de `assets`. Si reescribes `assets`, esa calibración de flash se pierde. La copia de `nvs_fab` o de `cal/zero` sigue valiendo si ya se migró.
5. Deja intactas la partición `nvs` en `0x9000` y, si no grabaste `assets`, la calibración de `0xFFF000`.

Si grabas solo la app y dejas la tabla vieja, `nvs_fab` no existe y el firmware sigue leyendo y escribiendo la NVS actual.

Tras el primer arranque con la tabla nueva, un reset de 3 segundos borra Wi-Fi y preferencias. Las claves del puente y la calibración siguen en `nvs_fab`.

## Escribir `nvs_fab` por USB

Genera una imagen NVS sin valores reales en el repo. Sustituye los marcadores en una copia local de `factory.csv`:

```
key,type,encoding,value
websocket,namespace,,
url,data,string,<websocket-url>
cf_id,data,string,<cf-id>
cf_secret,data,string,<cf-secret>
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
