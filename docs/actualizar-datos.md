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

## Índices ocupados

Los spawns, las bolsas de evento y varias configuraciones nombran a los
monstruos, ítems y skills por su índice. Si agregaste uno propio en un índice
que la versión nueva usa para otra cosa, tu fila queda (es tuya), pero todo lo
nuevo que nombra ese índice va a apuntar a ella: un spawn de Kalima haría
aparecer tu monstruo.

Por eso, en cada arranque, `mu-data upgrade` compara `Monster/Monster.txt`,
`Item/Item.txt` y `Skill/Skill.txt` con los de la versión y avisa de cada índice
que en tus datos tiene otro nombre:

```
mu-data upgrade: ATENCION, 1 indice(s) ocupados en /opt/mu/Data:
  Monster/Monster.txt: el índice 147 es "Mi jefe" en tus datos y "Aegis" en esta versión
```

El aviso se repite hasta que lo resolvés: mové tu fila a un índice libre (del
900 en adelante no los usa ninguna versión) junto con los spawns, bolsas y
drops que la nombran, y poné en el índice ocupado la fila de la versión. Está
en los datos de fábrica (`/opt/mu/Factory/Data/`, en el mismo archivo) y en el
`upgrade.log` de la primera corrida, como un conflicto. No alcanza con borrar la
tuya: una fila borrada no vuelve sola. Un ítem que la versión sólo renombró no
da aviso: se actualiza solo.

En la 0.99, Kalima ocupa los monstruos 144–149, 160, 161, 174–179, 183–197 y
260–275.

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
  mu-data upgrade <datos de la versión> <tus datos> --base <Baseline/0.98-Data.txt> --base <Baseline/0.97-Data.txt>
  ```

  `--base` hace falta sólo la primera vez, para datos que vienen de una línea
  anterior; después la referencia queda guardada en `.mu-data/manifest.txt`.
  Con más de una, se usa la que más se parece a tus datos (el resumen dice
  cuál), así un volumen de la 0.97 se mide contra la fábrica de la 0.97.

## Límites

- Trabaja línea por línea: una fila partida en varias líneas no se reconoce.
- Las líneas base que trae son la 0.98 y la 0.97.57. Desde una 0.97 más vieja,
  primero hay que hacer los pasos de las guías hasta la 0.97.57: lo que cambió
  entre esa versión y la tuya no se distingue de una edición y queda como está.
- El aviso de índices ocupados mira sólo las tres tablas con índice; no revisa
  que tus spawns o bolsas nombren índices que existan.
- No valida los datos resultantes. `mu-data validate <Data>` revisa los `.toml`.
