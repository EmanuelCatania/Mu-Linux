# Releases y versiones del juego

El repositorio mantiene varias versiones del juego a la vez: 0.97, 0.98, 0.99... Cada una es una **línea** con sus propios números (`0.97.59`, `0.98.00`) y sus propias imágenes de Docker.

## Imágenes de Docker

| Tag | Server | Las demás |
|---|---|---|
| `0.97.xx` | `emapupi/mu-linux-97k` | `mu-linux-97k-mysql`, `-web`, `-mu-editor`, `-pterodactyl` |
| `0.98.xx` | `emapupi/mu-linux-98` | `mu-linux-98-mysql`, `-web`, `-mu-editor`, `-pterodactyl` |
| `0.99.xx` | `emapupi/mu-linux-99` | igual |

- `latest` es la última Release estable **de esa línea**. Un arreglo de la 0.97 publicado después de la 0.98 mueve sólo el `latest` de la 0.97.
- `latest` nunca retrocede: volver a publicar un tag viejo no lo mueve. Las pre-releases tampoco.
- Lo decide `.github/scripts/release_line.py` a partir del tag. Una línea nueva no necesita cambios en el workflow; el token de Docker Hub tiene que poder crear los repos, o hay que crearlos antes a mano.

## Publicar una Release

1. **Tag:** el número solo (`0.97.60`), sin `v`.
2. **Título:** la versión del juego adelante, para que la lista se entienda aunque se mezclen por fecha: `MU 0.97 · 0.97.60`, `MU 0.98 · 0.98.01`.
3. **"Set as the latest release":** marcalo sólo en la línea recomendada. GitHub muestra una sola como *Latest* en la portada del repo; un arreglo de otra línea se publica con esa casilla destildada. No afecta a Docker.
4. **Pre-release:** publica las imágenes con su número, pero no mueve `latest`.

## Arreglos en varias líneas

Un arreglo que sirve para todas entra en la línea más vieja que se mantiene y de ahí se mergea hacia arriba (0.97 → 0.98 → 0.99). Lo propio de una versión entra directo en la suya.
