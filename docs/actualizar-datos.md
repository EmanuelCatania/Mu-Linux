# Actualización de los datos al cambiar de versión

`Data/` y `GameServer/Data` son volúmenes: se llenan desde la imagen la primera
vez y después quedan como los dejaste. Hasta la 0.98 cada versión traía una
lista de archivos para copiar a mano. Desde la 0.99 el server lo hace solo al
arrancar, sin pisar lo que editaste.

## Qué hace

Antes de levantar los servers, `mu-data upgrade` compara tres cosas: los datos
de fábrica de la versión que estás instalando, los tuyos, y cómo eran los de
fábrica la última vez que se actualizó. Con eso decide, fila por fila:

| situación | resultado |
|---|---|
| fila, clave, tabla o archivo nuevo de la versión | se agrega |
| cambió en la versión y vos no lo habías tocado | se actualiza |
| lo editaste y la versión no lo cambió | queda el tuyo |
| lo borraste | no vuelve |
| lo editaste y la versión también lo cambió | queda el tuyo y se avisa |

"Fila" es una línea de un `.txt` (un ítem de `Item.txt`, un skill, un monstruo,
un mensaje), una tabla `[clave]` de un `.toml` o una clave de un `.dat`.

Un archivo que no se puede partir en filas (los `Spawns.toml`, las bolsas de
evento, los terrenos) se trata entero con la misma regla. Si lo editaste y la
versión también lo cambió, queda el tuyo y el de fábrica aparece al lado como
`<archivo>.nuevo`, para que pases a mano lo que te interese y lo borres.

## Dónde mirar

- `Data/.mu-data/upgrade.log`: qué se agregó, qué se actualizó y los conflictos,
  con la fila de fábrica de cada uno.
- `Data/.mu-data/backup/<fecha>/`: copia de cada archivo antes de cambiarlo.
- El log del contenedor muestra el resumen en cada arranque.

Lo mismo para la configuración, en `GameServer/Data/.mu-data/`.

## Opciones

- `MU_DATA_UPGRADE=0` lo apaga: los datos quedan como están y lo nuevo se copia
  a mano.
- Para ver qué haría sin cambiar nada:

  ```sh
  docker compose exec server mu-data upgrade /opt/mu/Factory/Data /opt/mu/Data --dry-run
  ```

- Sin Docker, con los datos de la versión nueva en otra carpeta:

  ```sh
  mu-data upgrade <datos de la versión> <tus datos> --base <Baseline/0.98-Data.txt>
  ```

  `--base` hace falta sólo la primera vez, para datos que vienen de la línea
  anterior; después la referencia queda guardada en `.mu-data/manifest.txt`.

## Límites

- Trabaja línea por línea: una fila partida en varias líneas no se reconoce.
- Si viene de una versión anterior a la 0.98, primero hay que hacer los pasos
  de la guía de la 0.98; sin esa base, lo editado y lo viejo no se distinguen y
  quedan como conflictos.
- No valida los datos resultantes. `mu-data validate <Data>` revisa los `.toml`.
