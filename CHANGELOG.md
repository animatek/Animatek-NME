# Changelog

Lo que cambia para quien lo usa, lo más reciente arriba. Lo de 2026, con todo el detalle, en
[`docs/CHANGELOG-2026.md`](docs/CHANGELOG-2026.md).

## Unreleased

## 0.31.0 (2026-12-31)

- AG1TEK sale con su nombre y con sus ocho knobs, en vez de como un Micro Modular con tres.
- Conectado a AG1TEK, las ocho variaciones son las mismas en los dos: las que guardas en uno aparecen en el otro.
- El primer parche que subes a un G1-Emu recién conectado ya no falla a veces con «Unfinished bubble error» (código 6): el nombre que NME le pone al emulador espera a que acabe la subida (G1-Emu #81).
- Los patches se dibujan hasta nueve veces más rápido: se nota al desplazarse y con el zoom, sobre todo en ventanas grandes.
- El nombre de un módulo ya no se mete debajo de sus controles.
- Mover la barra vertical del NoteSeqB ya no cambia la segunda nota, y un NoteSeqB recién puesto se abre a la misma altura tras guardarlo.
- Tender un cable donde ya había otro igual ya no deja un paso de deshacer que borraba el que estaba.
- Se abren bien los patches escritos dos veces en el mismo archivo y los que llevan algo delante, como los sacados de un correo o de un Mac.
- En Linux, NME ocupa 12 MB en vez de 20.
- Cargar otro parche mientras el anterior aún se está subiendo, o se ha quedado sin respuesta, ya no falla con «Unfinished bubble error» (código 6): NME cierra antes la subida pendiente (G1-Emu #81).
