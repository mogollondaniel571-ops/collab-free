# v1.7.0
- Nuevo sistema de "en uso": cuando alguien selecciona un bloque, queda bloqueado para los demás (se ve un borde fino y, debajo, "En uso" con su nombre). Nadie más lo puede seleccionar ni cambiar mientras tanto.
- Los cambios de lo que tienes seleccionado ya no se mandan mientras lo mueves: se mandan todos juntos cuando lo sueltas (lo deseleccionas). Esto evita los objetos duplicados y que reaparezcan.
- Ya no hay capa de color sobre lo que usa otra persona.
- Los ajustes del nivel (colores, fondo, canción...) y los cursores siguen en tiempo real.

# v1.6.6
- Los objetos que el mod ya quitó pero el juego dejó en el nivel nunca se vuelven a mandar a la sala como "nuevos" (esto hacía que objetos borrados o movidos reaparecieran para todos).
- El mod le dice su versión al servidor. El servidor no deja entrar a salas a quien tenga una versión más vieja que la v1.6.6, para que no se mezclen versiones.

# v1.6.5
- Arreglo de las copias a 2 píxeles: al mover o borrar un objeto de otro jugador, el mod ya no deja el objeto viejo en tu nivel (antes pasaba con objetos fuera de pantalla y luego se mandaba a la sala como "nuevo").
- El servidor ya no rechaza objetos idénticos (Copy+Paste encima vuelve a funcionar). Solo rechaza "fantasmas": el objeto viejo que otro jugador manda como nuevo justo después de que lo moviste o borraste.

# v1.6.4
- Red de seguridad contra la multiplicación de objetos: el servidor rechaza un objeto idéntico a uno que ya existe (mismo bloque, misma posición) y el mod lo quita de tu nivel.

# v1.6.3
- Arreglo contra la multiplicación de objetos: los objetos que llegan de la sala se registran por lo que realmente quedó en el nivel, no por lo que devuelve el juego.

# v1.6.2
- Arreglo de cierres del juego: ya no se intenta quitar un objeto que ya no está en el nivel, ni se cargan objetos de la sala mientras pruebas el nivel o cambia la pantalla.

# v1.6.1
- Arreglo contra duplicación de objetos: al entrar o volver a abrir el nivel de la sala, todo lo que sobra de tu copia local se quita de forma más segura, y ya no se deja ningún objeto de más sin asociar a la sala.

# v1.6.0
- Chat de voz en la sala: hablas y escuchas a tus amigos mientras editan. El micrófono está abierto por defecto y Shift derecho lo silencia o lo activa (también el botón MIC arriba a la derecha).
- Un puntito verde junto al cursor de quien está hablando.
- Ajustes: activar/desactivar la voz y volumen.
- Solo manda audio cuando hablas, así gasta muy poco internet.

# v1.5.1
- Actualizado a Geode v6.0.0 (la versión oficial para Geometry Dash 2.2091). El instalador ahora baja esa.
- Quitadas las hitboxes y el rastro. El noclip se queda.

# v1.5.0
- La canción del nivel ahora se baja sola si no la tenías: todos escuchan la música y pueden poner los objetos al ritmo.
- Las invitaciones ya no salen en ventanita: llegan solo al buzón (botón Collab en tu perfil y en el menú principal). El buzón se revisa en el servidor cada 15 segundos, así ya no se pierden.
- Triggers en tiempo real: mientras tienes abierta la ventana de un trigger, los demás ven los cambios casi al instante (y al cerrarla se mandan de una).
- Nuevo: ver hitboxes de objetos y jugador en todos los modos (cubo, nave, bola, ufo, wave, robot, spider, swing y duales), con rastro para calcular frame perfects. Se prende en la pausa o en los ajustes del mod.
- Nuevo: noclip (solo en tus niveles del editor). Se prende en la pausa.

# v1.4.0
- Chat dentro del editor (botón de mensaje arriba a la derecha), con aviso de mensajes nuevos.
- Ves con un borde de su color lo que tiene seleccionado cada uno.
- Aviso cuando otra persona está cambiando lo mismo que tú.
- Botón "!" para marcar un lugar: todos ven una flecha y pueden ir desde el chat.
- Toca a alguien en la lista de la sala para ir a donde está.
- El anfitrión puede pasar el mando, poner a alguien en "solo mirar" o sacarlo de la sala.
- Las salas ya no se pierden si el servidor se reinicia: se recuperan con la copia guardada de quien vuelva primero.
- El servidor se mantiene despierto solo.
- Las invitaciones se guardan en el servidor aunque cierres el juego.
- Ctrl+Z ya no revive ni duplica cosas que cambió otra persona.
- Los niveles grandes se cargan por partes, sin congelar el juego.
- Tu cuenta queda protegida con una llave secreta: nadie más puede entrar con ella mientras la usas.
- Arreglado: la canción del nivel ya se pasa bien y no vuelve a la vieja.
- Arreglado: si tienes abiertos los ajustes mientras otro cambia la canción, al cerrarlos no se pisa la nueva.
- Arreglado: si te invitan otra vez a la misma sala, la ventanita vuelve a salir.
- Puedes invitar a amigos que no tienen el juego abierto: les llega al abrirlo.
- La sala ya no se cierra por problemas de internet: sigue reintentando.
- Más liviano: revisa los cambios con menos trabajo en niveles grandes.

# v1.3.0
- Si sales del nivel sigues en la sala. Al volver a abrirlo se baja todo lo que hicieron los demás.
- Si cierras el juego, al abrirlo vuelves solo a tu sala (mientras el servidor siga prendido).
- Solo sales de la sala con el botón "Salir de la sala" (ventana Collab dentro del nivel).
- Máximo una sala a la vez.
- Lista de quién está en la sala: editando, probando el nivel o fuera del editor.
- La canción, los efectos de sonido, el fondo, el piso y todos los ajustes del nivel se pasan en tiempo real.
- Los ajustes de triggers y objetos (grupos, tiempos, etc.) se ven en tiempo real.
- Cuando alguien prueba el nivel, los demás ven su cubo (con su ícono y colores).
- Las invitaciones se guardan en tu perfil (botón Collab) si no respondes a tiempo.
- La ventana de invitación no se pierde si cambias de pantalla en los menús.
- Sirve con niveles ya avanzados: crea la sala con tu nivel y que te ayuden a decorarlo.

# v1.2.0
- Versión para Android (32 y 64 bits).
- En Android tu cursor se muestra en el centro de la pantalla.

# v1.1.0
- Arreglado: el mod te sacaba de la sala solo.
- Las invitaciones ahora se ven aunque estés en el editor.
- Ajustes del nivel en tiempo real (experimental).

# v1.0.0
- Primera versión.
