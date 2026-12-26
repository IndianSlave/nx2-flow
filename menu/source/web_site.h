// SPDX-License-Identifier: GPL-2.0-or-later
// Made by tools/embed_web.py from web/: not to be edited.
#pragma once

#include <cstddef>

namespace Web {
struct SiteFile {
    const char* path;
    const char* type;
    const char* data;
    std::size_t size;
};
inline constexpr SiteFile kSiteFiles[] = {
    {"/", "text/html; charset=utf-8",
R"NX2WEB(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>nx2-flow</title>
<link rel="stylesheet" href="/app.css">
<script src="/app.js" defer></script>
</head>
<body>
<header id="top" hidden>
  <div class="brand">nx2-flow</div>
  <nav>
    <a href="#home" data-i18n="Home">Home</a>
    <a href="#games" data-i18n="Library">Library</a>
    <a href="#send" data-i18n="Send games">Send games</a>
    <a href="#files" data-i18n="Files">Files</a>
  </nav>
  <div class="right">
    <select id="lang" aria-label="Language"><option value="en">English</option><option value="es">Español</option></select>
    <button id="logout" class="ghost" data-i18n="Log out">Log out</button>
  </div>
</header>
<main id="main"></main>
<div id="toast" role="status" hidden></div>
</body>
</html>
)NX2WEB",
     858},
    {"/app.js", "text/javascript; charset=utf-8",
R"NX2WEB(// SPDX-License-Identifier: GPL-2.0-or-later
// nx2-flow's web manager: the page (menu/source/web.h has what it is for). Plain JavaScript, nothing from outside.
'use strict';

// ---------------------------------------------------------------------------------------------- words

const ES = {
  'Home': 'Inicio', 'Library': 'Biblioteca', 'Send games': 'Enviar juegos', 'Files': 'Archivos', 'Log out': 'Cerrar sesión',
  'Password': 'Contraseña', 'Log in': 'Entrar', 'Wrong password': 'Contraseña incorrecta',
  'The password is in the console: Settings > Transfer > Web manager.': 'La contraseña está en la consola: Ajustes > Transferencia > Gestor web.',
  'Menu': 'Menú', 'SD card': 'Tarjeta SD', 'free of': 'libres de', 'Games': 'Juegos', 'Games folder': 'Carpeta de juegos',
  'Last runs that ended badly': 'Últimos arranques que acabaron mal', 'None. Every game ended well.': 'Ninguno. Todos los juegos acabaron bien.',
  'Search': 'Buscar', 'No games.': 'No hay juegos.', 'Settings': 'Ajustes', 'Patches': 'Parches', 'Logs': 'Registros', 'Saves': 'Partidas',
  'Save': 'Guardar', 'Saved': 'Guardado', 'Default': 'Por defecto', 'Other settings': 'Otros ajustes', 'Add a setting': 'Añadir un ajuste',
  'key': 'clave', 'value': 'valor', 'Add': 'Añadir', 'Remove': 'Quitar', 'On': 'Activado', 'Off': 'Desactivado', 'Some on': 'Algunos activados',
  'No patches yet.': 'Aún no hay parches.', 'Send a patch (.ips, .ips32, .pchtxt)': 'Enviar un parche (.ips, .ips32, .pchtxt)',
  'Folder name': 'Nombre de la carpeta', 'Send': 'Enviar', 'Detailed log': 'Registro detallado',
  'Logs every system call, for reports. Slows down loading.': 'Registra cada llamada al sistema, para informes. Hace la carga más lenta.',
  'View': 'Ver', 'Download': 'Descargar', 'No logs yet: start the game once.': 'Aún no hay registros: arranca el juego una vez.',
  'No saves on the card.': 'No hay partidas en la tarjeta.', 'Download as .zip': 'Descargar como .zip',
  'Drop NUP, NSP or XCI files here, or': 'Suelta aquí archivos NUP, NSP o XCI, o', 'choose them': 'elígelos',
  'They go to': 'Van a', 'On a FAT32 card a file of 4 GB or more is sent in parts (.001, .002...).': 'En una tarjeta FAT32, un archivo de 4 GB o más se envía en partes (.001, .002...).',
  'A send cut short goes on from where it was: send the same file again.': 'Un envío interrumpido sigue donde se quedó: vuelve a enviar el mismo archivo.',
  'Waiting': 'En espera', 'The network was lost': 'Se perdió la red', 'Sending': 'Enviando', 'Done': 'Hecho', 'Failed': 'Falló', 'Stop': 'Parar', 'Stopped': 'Parado',
  'Name': 'Nombre', 'Size': 'Tamaño', 'Changed': 'Modificado', 'New folder': 'Carpeta nueva', 'Upload files': 'Subir archivos',
  'Rename': 'Renombrar', 'Delete': 'Borrar', 'New name': 'Nombre nuevo',
  'Delete it? This can\'t be undone.': '¿Borrarlo? No se puede deshacer.', 'Sure? It is deleted for good.': '¿Seguro? Se borra para siempre.',
  'Empty folder.': 'Carpeta vacía.', 'The menu looks for games again by itself.': 'El menú vuelve a buscar juegos solo.',
  'Changes count from the game\'s next start.': 'Los cambios cuentan desde el siguiente arranque del juego.',
  'version': 'versión', 'starts with': 'arranca con', 'Title id': 'Title id', 'Folder': 'Carpeta', 'Speed': 'Velocidad',
  'Not on the shelf (no game of this id is listed).': 'No está en la estantería (no hay ningún juego con este id).',
  'Error': 'Error', 'Logged out': 'Sesión cerrada', 'Back': 'Volver',
};

// The menu's own texts the page is sent in English (a game's settings, how a run ended, the server's errors): the same
// Spanish as the menu's (menu/lang/es.txt), for a page and a menu that say the same.
Object.assign(ES, {
  'A box under each line': 'Una caja bajo cada línea',
  'A faster CPU all the time, not only while the game loads. The console slows the GPU down for it, so most games LOSE frames. Only for a game held back by the CPU.': 'Una CPU más rápida todo el tiempo, no solo mientras carga el juego. La consola frena la GPU a cambio, así que la mayoría de los juegos PIERDEN fotogramas. Solo para un juego al que limita la CPU.',
  'a fault': 'un fallo',
  'a jump to a place with no code (instruction abort)': 'un salto a un sitio sin código (instruction abort)',
  'a misaligned access': 'un acceso desalineado',
  'a patch is a .ips, .ips32 or .pchtxt file, in a folder of a plain name': 'un parche es un archivo .ips, .ips32 o .pchtxt, en una carpeta de nombre sencillo',
  'a setting\'s name or value can\'t be written:': 'el nombre o el valor de un ajuste no se puede escribir:',
  'A Switch game is made for three cores. Six: its main thread keeps a core to itself and its other threads also run on the Switch 2\'s cores 3 to 5. The overlay switches it too (More CPU cores). If the game doesn\'t start, or crashes, with Six, set it back to Three.': 'Un juego de Switch está hecho para tres núcleos. Seis: su hilo principal tiene un núcleo para él solo y sus otros hilos se ejecutan también en los núcleos 3 a 5 de la Switch 2. El overlay también lo cambia (Más núcleos de CPU). Si el juego no arranca, o se cierra, con Seis, vuelve a ponerlo en Tres.',
  'a system call the kernel didn\'t allow': 'una llamada al sistema que el núcleo no permitió',
  'Add-on content (DLC)': 'Contenido descargable (DLC)',
  'Advanced: memory the game loader keeps for itself. Empty: automatic.': 'Avanzado: la memoria que el cargador de juegos guarda para sí. Vacío: automática.',
  'Advanced: the memory the game is told it has. Empty: automatic.': 'Avanzado: la memoria que se le dice al juego que tiene. Vacío: automática.',
  'Always': 'Siempre',
  'AMD\'s FSR 1 on the finished picture: a game that shows 720p is made 1080p and sharpened, one at 1080p is sharpened only. It costs some GPU. The overlay switches it too; the last choice gives the game the 16 MB it keeps ready.': 'FSR 1 de AMD sobre la imagen terminada: un juego que muestra 720p pasa a 1080p y se enfoca; uno a 1080p solo se enfoca. Consume algo de GPU. El overlay también lo cambia; la última opción da al juego los 16 MB que deja reservados.',
  'an instruction the processor doesn\'t know': 'una instrucción que el procesador no conoce',
  'Automatic': 'Automática',
  'bad path': 'ruta no válida',
  'bad request': 'petición no válida',
  'Changes only the picture the game makes (its size and detail), as it would in that mode. It doesn\'t change the console\'s speeds: that is Docked speeds in handheld. Docked while in handheld: a larger picture at the handheld speeds. Some games show fewer frames.': 'Cambia solo la imagen que hace el juego (su tamaño y detalle), como lo haría en ese modo. No cambia las velocidades de la consola: eso es Velocidad de sobremesa en portátil. Sobremesa en modo portátil: una imagen más grande con las velocidades de portátil. Algunos juegos muestran menos fotogramas.',
  'Chinese (Simplified)': 'Chino (simplificado)',
  'Chinese (Traditional)': 'Chino (tradicional)',
  'Compact': 'Compacto',
  'Compat memory': 'Memoria de compat',
  'Console mode': 'Modo de la consola',
  'Console\'s': 'El de la consola',
  'could not make': 'no se pudo crear',
  'could not rename': 'no se pudo renombrar',
  'could not write': 'no se pudo escribir',
  'Covers': 'Carátulas',
  'CPU boost': 'Impulso de CPU',
  'CPU cores': 'Núcleos de CPU',
  'Default': 'Predeterminado',
  'Docked': 'Sobremesa',
  'Docked speeds in handheld': 'Velocidad de sobremesa en portátil',
  'Dutch': 'Neerlandés',
  'English (UK)': 'Inglés (Reino Unido)',
  'English (US)': 'Inglés (EE. UU.)',
  'folder': 'carpeta',
  'Force frame rate (EXPERIMENTAL)': 'Forzar fotogramas (EXPERIMENTAL)',
  'Frame rate limit': 'Límite de fotogramas',
  'Frame rate only': 'Solo fotogramas',
  'Frame rate panel': 'Panel de fotogramas',
  'French': 'Francés',
  'French (Canada)': 'Francés (Canadá)',
  'Full': 'Completo',
  'Game language': 'Idioma del juego',
  'game loader': 'el cargador de juegos',
  'Game\'s own': 'El del juego',
  'German': 'Alemán',
  'Given': ')NX2WEB"
R"NX2WEB(Se le da',
  'Given to the game, or left out.': 'Se le da al juego, o se deja fuera.',
  'GPU frame time': 'Tiempo de fotograma de la GPU',
  'Graphs': 'Gráficas',
  'Handheld': 'Portátil',
  'Handheld or docked, besides the frame rate.': 'Portátil o sobremesa, además de los fotogramas.',
  'Hidden': 'Oculto',
  'Hidden: the panel stays off until the overlay\'s menu turns it on; what it shows is kept. The overlay\'s Performance panel row is this one.': 'Oculto: el panel queda apagado hasta que el menú del overlay lo enciende; lo que muestra se conserva. La fila Panel de rendimiento del overlay es esta.',
  'How much the panel shows, and how.': 'Cuánto muestra el panel, y cómo.',
  'How often the screen refreshes: it isn\'t the game\'s fps. Automatic: 120 Hz with a limit of 40 or 120 fps, else as the console has it. A screen that can\'t do 120 Hz stays at 60. Experimental.': 'Cada cuánto se refresca la pantalla: no son los fps del juego. Automática: 120 Hz con un límite de 40 o 120 fps; si no, como la tenga la consola. Una pantalla que no admita 120 Hz se queda en 60. Experimental.',
  'How see-through the panel is.': 'Lo transparente que es el panel.',
  'In handheld on a charger, the speeds the console uses docked: a faster GPU. It does nothing docked or on the battery, and it isn\'t Nintendo\'s Handheld Mode Boost. More heat, and the charger may not keep the battery up.': 'En portátil con el cargador puesto, las velocidades que usa la consola en sobremesa: una GPU más rápida. No hace nada en sobremesa ni con batería, y no es el Handheld Mode Boost de Nintendo. Más calor, y el cargador puede no mantener la batería.',
  'Italian': 'Italiano',
  'Japanese': 'Japonés',
  'Korean': 'Coreano',
  'Launch screen': 'Pantalla de inicio',
  'LayeredFS': 'LayeredFS',
  'Left out': 'Fuera',
  'Library': 'Biblioteca',
  'Loader reserve (MB)': 'Reserva del cargador (MB)',
  'log in first': 'inicia sesión primero',
  'Measured': 'Medido',
  'Memory kept for the Switch 2\'s Switch graphics code. Less gives the game more, for heavy texture mods; it adds no frames. Too little may break the graphics or CRASH the game, even hours into it: save often.': 'Memoria reservada para el código gráfico de la Switch 2 para juegos de Switch. Menos deja más al juego, para mods de texturas pesados; no añade fotogramas. Demasiado poca puede estropear los gráficos o CERRAR el juego, incluso tras horas jugando: guarda a menudo.',
  'memory read or written where there is none (data abort)': 'memoria leída o escrita donde no la hay (data abort)',
  'no such call': 'no existe esa llamada',
  'no such folder': 'no existe esa carpeta',
  'no such game': 'no existe ese juego',
  'no such patch folder': 'no existe esa carpeta de parches',
  'not all of it could be deleted': 'no se pudo borrar todo',
  'not found': 'no encontrado',
  'Not measured': 'Sin medir',
  'Not measured: the GPU\'s time for each frame isn\'t timed (the panel shows no GPU time).': 'Sin medir: no se cronometra el tiempo de la GPU en cada fotograma (el panel no muestra tiempo de GPU).',
  'Off': 'No',
  'Off, no memory kept': 'No, sin memoria reservada',
  'On': 'Sí',
  'On a charger': 'Con el cargador puesto',
  'On, sharper': 'Sí, más nítido',
  'One box': 'Una caja',
  'One box under the whole panel, or a box under each of its lines.': 'Una caja bajo todo el panel, o una caja bajo cada una de sus líneas.',
  'only a local network\'s computers are answered': 'solo se responde a los ordenadores de la red local',
  'Panel background': 'Fondo del panel',
  'Panel on the screen': 'Panel en pantalla',
  'Panel opacity': 'Opacidad del panel',
  'Panel shows console mode': 'El panel muestra el modo de la consola',
  'Panel shows CPU': 'El panel muestra la CPU',
  'Panel shows GPU': 'El panel muestra la GPU',
  'Panel shows memory': 'El panel muestra la memoria',
  'Panel shows resolution': 'El panel muestra la resolución',
  'Past the game\'s own limit, for a game that waits for the screen. Over 60 fps only a 120 Hz screen shows them. COMPLETELY EXPERIMENTAL: a game that counts its time in frames runs much too fast, and some can\'t be forced at all.': 'Por encima del límite del propio juego, para un juego que espera a la pantalla. Por encima de 60 fps solo una pantalla de 120 Hz los muestra. COMPLETELY EXPERIMENTAL: a game that counts its time in frames runs much too fast, and some can\'t be forced at all.',
  'Performance': 'Rendimiento',
  'Portuguese': 'Portugués',
  'Portuguese (Brazil)': 'Portugués (Brasil)',
  'Reported RAM (MB)': 'RAM indicada (MB)',
  'Russian': 'Ruso',
  'Saved data': 'Datos guardados',
  'Screen refresh rate': 'Frecuencia de la pantalla',
  'Shown': 'Visible',
  'Shows the panel with the frame rate at the top left from the start.': 'Muestra desde el principio el panel con los fotogramas arriba a la izquierda.',
  'Six (wide)': 'Seis (amplio)',
  'Skipped': 'Omitida',
  'Solid': 'Opaco',
  'Spanish': 'Español',
  'Spanish (Latin America)': 'Español (Latinoamérica)',
  'Start': 'Inicio',
  'System': 'Sistema',
  'the card has': 'la tarjeta tiene',
  'the console closed the program for a fault': 'la consola cerró el programa por un fallo',
  'the console\'s keys are never sent from the card': 'las claves de la consola nunca se envían desde la tarjeta',
  'The CPU\'s load, besides the frame rate.': 'La carga de la CPU, además de los fotogramas.',
  'the game asked the console to switch to another program inside a multi-program title (nn::oe::ExecuteProgram, e.g. an arcade minigame or sub-mode). The loader does not support multi-program switching yet; the request was kept from the system so the title this was started over is not marked corrupted': 'el juego pidió a la consola pasar a otro programa dentro de un título con varios (nn::oe::ExecuteProgram, p. ej. un minijuego arcade o un submodo). El cargador aún no admite cambiar de programa; la petición no se pasó al sistema para que el título sobre el que se inició no quede marcado como dañado',
  'the game called a function that none of its modules has (the log\'s last "[load]" line names it)': 'el juego llamó a una función que no tiene ninguno de sus módulos (la última línea "[load]" del log la nombra)',
  'the game called a function that none of its modules has (the log\'s lines "no module defines" name what was missing)': 'el juego llamó a una función que no tiene ninguno de sus módulos (las líneas "no module defines" del log dicen qué faltaba)',
  'The game loader\'s overlay: as the game\'s kind says, on or off.': 'El overlay del cargador de juegos: según el tipo de juego, activado o desactivado.',
  'The game\'s mods and patches, used or not.': 'Los mods y parches del juego, usados o no.',
  'the game\'s modules could not be put in memory (the log\'s lines that begin "[load]" say which and why)': 'no se pudieron cargar en memoria los módulos del juego (las líneas del log que empiezan por "[load]" dicen cuáles y por qué)',
  'the game\'s NUP file could not be read, or holds a game this loader can\'t run (the log\'s lines that begin "[game]" say which and why)': 'no se pudo leer el archivo NUP del juego, o tiene un juego que este cargador no puede ejecutar (las líneas del log que empiezan por "[game]" dicen cuál y por qué)',
  'The game\'s resolution, besides the frame rate.': 'La resolución del juego, además de los fotogramas.',
  'the game\'s SDK ended the program itself (an abort: the lines before "Break" at the log\'s end say what it had just asked for)': 'el SDK del juego terminó el programa por su cuenta (un abort: las líneas antes de "Break", al final del log, dicen qué acababa de pedir)',
  'the game\'s SDK ended the program itself (an abort: the lines before "Break" at the log\'s end say what it had just asked for). The console still had memory the game wasn\'t told of: if the game ended for lack of memory, a larger figure may let it run (Advanced options, memory: 8992)': 'el SDK del juego terminó el programa por su cuenta (un abort: las )NX2WEB"
R"NX2WEB(líneas antes de "Break", al final del log, dicen qué acababa de pedir). A la consola aún le quedaba memoria de la que no se le dijo al juego: si terminó por falta de memoria, una cifra mayor puede dejarlo funcionar (Opciones avanzadas, memoria: 8992)',
  'the game\'s SDK ended the program: it read the game\'s files and found them damaged (a file system result of the "data is corrupted" kind). Install the port again, the game\'s files with it, and see that the card has room for them': 'el SDK del juego terminó el programa: leyó los archivos del juego y los encontró dañados (un resultado del sistema de archivos del tipo "data is corrupted"). Vuelve a instalar el port, con los archivos del juego, y comprueba que la tarjeta tiene sitio para ellos',
  'The GPU\'s load, besides the frame rate.': 'La carga de la GPU, además de los fotogramas.',
  'The language the game is told the console is in.': 'El idioma en el que se le dice al juego que está la consola.',
  'the last run left no word (closed from the HOME menu, or a fault): its crash.txt is written as it next starts': 'la última partida no dejó aviso (cerrada desde el menú HOME, o un fallo): su crash.txt se escribe la próxima vez que arranque',
  'The memory the game has used, of all it can use, besides the frame rate.': 'La memoria que ha usado el juego, de toda la que puede usar, además de los fotogramas.',
  'The most frames a second, in place of the game\'s own limit. A game with a limit of its own besides, or too heavy for the console, stays below. Experimental. Many games count their time in frames: they run too fast or too slow, or misbehave. Set it back if this one does.': 'Los fotogramas por segundo como máximo, en lugar del límite del propio juego. Un juego que además tenga su propio límite, o que sea demasiado pesado para la consola, se queda por debajo. Experimental. Muchos juegos cuentan el tiempo en fotogramas: van demasiado rápido o demasiado lento, o fallan. Vuelve a ponerlo como estaba si a este le pasa.',
  'the piece was cut short (the network, or the card is full)': 'el trozo llegó cortado (la red, o la tarjeta está llena)',
  'the program ended itself (a break)': 'el programa terminó por su cuenta (un break)',
  'the run ended with no word to the program, and the console\'s records couldn\'t be asked: it was closed from the HOME menu, or the console was turned off, or it ended in a fault': 'la partida terminó sin avisar al programa, y no se pudieron consultar los registros de la consola: se cerró desde el menú HOME, se apagó la consola o terminó en un fallo',
  'The screen\'s variable refresh while the game runs. Some screens flicker with it when the frame rate jumps: set it to Off then.': 'La frecuencia variable de la pantalla mientras se ejecuta el juego. Algunas pantallas parpadean con ella cuando los fotogramas saltan: entonces ponlo en No.',
  'The size the game\'s 3D is drawn at; the picture the TV gets keeps its size. More: sharper and slower. Less: faster. The overlay\'s Experimental page changes it while playing. COMPLETELY EXPERIMENTAL: it may CRASH the game or break its picture. A Switch 2 game gives its own memory for it: above 720p it may not work. Set it back to Game\'s own if anything goes wrong.': 'El tamaño al que se dibuja el 3D del juego; la imagen que recibe la tele mantiene su tamaño. Más: más nítido y más lento. Menos: más rápido. La página Experimental del overlay lo cambia mientras juegas. COMPLETELY EXPERIMENTAL: it may CRASH the game or break its picture. A Switch 2 game gives its own memory for it: above 720p it may not work. Set it back to Game\'s own if anything goes wrong.',
  'The style\'s screen and intro when this game is chosen. Skipped: A on it starts it at once.': 'La pantalla e introducción del estilo al elegir este juego. Omitida: A sobre él lo inicia al momento.',
  'there is a file of that name already: nothing is written over': 'ya hay un archivo con ese nombre: no se sobrescribe nada',
  'there is something of that name already': 'ya hay algo con ese nombre',
  'this can\'t be deleted from here': 'esto no se puede borrar desde aquí',
  'Three (as made)': 'Tres (como se hizo)',
  'too large for a patch': 'demasiado grande para un parche',
  'Troubleshooting': 'Solución de problemas',
  'Unchanged': 'Sin cambios',
  'Unlocked': 'Sin límite',
  'Variable refresh (VRR)': 'Frecuencia variable (VRR)',
  'wrong password': 'contraseña incorrecta',
});
let lang = localStorage.getItem('nx2-lang') || ((navigator.language || 'en').toLowerCase().startsWith('es') ? 'es' : 'en');
// (the menu's own texts the page is sent in English: a few made of pieces, each piece put in the language by itself)
const PATTERNS = [
  [/^error (\S+): (.+)$/, (m) => 'error ' + m[1] + ': ' + t(m[2])],
  [/^(could not write|could not make|could not rename|a setting's name or value can't be written:) (.+)$/, (m) => t(m[1]) + ' ' + m[2]],
  [/^the card has (.+)$/, (m) => t('the card has') + ' ' + m[1]],
];
function t(s) {
  if (lang !== 'es' || s == null || s === '') return s;
  if (ES[s]) return ES[s];
  for (const [re, f] of PATTERNS) { const m = re.exec(s); if (m) return f(m); }
  return s;
}
// A help with a warning after its \x02: each part by itself, as the menu draws them.
function tx(s) {
  const whole = (s || '').replace(/\x02/g, ' ');
  return t(whole) !== whole ? t(whole) : (s || '').split('\x02').map(t).join(' ');
}

// ---------------------------------------------------------------------------------------------- little helpers

const $ = (sel, root = document) => root.querySelector(sel);
function el(tag, attrs = {}, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs)) {
    if (v === undefined || v === null || v === false) continue;
    if (k === 'class') e.className = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (k === 'text') e.textContent = v;
    else e.setAttribute(k, v === true ? '' : v);
  }
  for (const kid of kids.flat()) {
    if (kid === null || kid === undefined || kid === false) continue;
    e.append(kid instanceof Node ? kid : document.createTextNode(String(kid)));
  }
  return e;
}
function size(n) {
  if (n >= 2 ** 30) return (n / 2 ** 30).toFixed(1) + ' GB';
  if (n >= 2 ** 20) return (n / 2 ** 20).toFixed(1) + ' MB';
  return Math.ceil(n / 1024) + ' KB';
}
function when(s) { return s ? new Date(s * 1000).toLocaleString(lang) : ''; }
let toastTimer;
function toast(text, error) {
  const box = $('#toast');
  box.textContent = text;
  box.className = error ? 'error' : '';
  box.hidden = false;
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => (box.hidden = true), error ? 6000 : 2500);
}
const q = (o) => Object.entries(o).map(([k, v]) => encodeURIComponent(k) + '=' + encodeURIComponent(v)).join('&');

// Every call: JSON back; X-Nx2 on what changes something (web.h: a page of another site can't send it).
async function api(call, args = {}, opts = {}) {
  const method = opts.method || 'GET';
  const headers = method === 'GET' ? {} : { 'X-Nx2': '1' };
  let body = opts.body;
  if (opts.form) {
    headers['Content-Type'] = 'application/x-www-form-urlencoded';
    body = q(opts.form);
  }
  const res = await fetch('/api/' + call + (Object.keys(args).length ? '?' + q(args) : ''), { method, headers, body, signal: opts.signal });
  if (res.status === 401 && call !== 'login') { showLogin(); throw new Error(t('Log in')); }
  const data = await res.json().catch(() => ({}));
  if (!res.ok && !opts.any) throw Object.assign(new Error(data.error || res.statusText), { status: res.status, data });
  return opts.any ? { status: res.status, data } : data;
}

// ---------------------------------------------------------------------------------------------- pages

const main = () => $('#main');
function page(...kids) { main().replaceChildren(...kids); }

function showLogin() {
  $('#top').hidden = true;
  const input = el('input', { type: 'password', autocomplete: 'current-pa)NX2WEB"
R"NX2WEB(ssword', placeholder: t('Password'), autofocus: true });
  const said = el('div', { class: 'bad' });
  const go = async (e) => {
    e.preventDefault();
    try {
      await api('login', {}, { method: 'POST', form: { password: input.value } });
      route();
    } catch (err) { said.textContent = t('Wrong password'); input.select(); }
  };
  page(el('form', { class: 'card login', onsubmit: go },
    el('h1', {}, 'nx2-flow'),
    el('div', { class: 'dim' }, t('The password is in the console: Settings > Transfer > Web manager.')),
    input, said, el('button', { class: 'primary', type: 'submit' }, t('Log in'))));
  input.focus();
}

async function homePage() {
  const h = await api('home');
  const used = h.total ? (h.total - h.free) / h.total : 0;
  const bar = el('div', { class: 'bar' }, el('div'));
  bar.firstChild.style.width = (used * 100).toFixed(1) + '%';
  const crashes = h.crashes.length
    ? el('table', {}, h.crashes.map((c) => el('tr', { class: 'click', onclick: () => (location.hash = '#game/' + c.id) },
        el('td', {}, el('strong', {}, c.title || c.id), el('div', { class: 'dim' }, c.id)),
        el('td', {}, el('div', { class: 'bad' }, t(c.record || c.ended)), c.record ? el('div', { class: 'dim' }, t(c.ended)) : null),
        el('td', { class: 'num dim' }, when(c.when)))))
    : el('div', { class: 'dim' }, t('None. Every game ended well.'));
  page(el('h1', {}, t('Home')),
    el('div', { class: 'stats' },
      el('div', { class: 'card stat' }, el('div', { class: 'label' }, t('Menu')), el('div', { class: 'big' }, h.version)),
      el('div', { class: 'card stat' }, el('div', { class: 'label' }, t('SD card') + (h.fs ? ' (' + h.fs.toUpperCase() + ')' : '')),
        el('div', { class: 'big' }, size(h.free)), el('div', { class: 'dim' }, t('free of') + ' ' + size(h.total)), bar),
      el('div', { class: 'card stat' }, el('div', { class: 'label' }, t('Games')), el('div', { class: 'big' }, h.games),
        el('div', { class: 'dim' }, t('Games folder') + ': ' + h.games_folder))),
    el('h2', {}, t('Last runs that ended badly')), el('div', { class: 'card' }, crashes));
}

function icon(g) {
  return g.icon ? el('img', { class: 'pic', src: '/api/icon?id=' + g.id, alt: '', loading: 'lazy' }) : el('div', { class: 'pic none' }, '🎮');
}

async function gamesPage() {
  const games = await api('games');
  const grid = el('div', { class: 'grid' });
  const search = el('input', { type: 'search', placeholder: t('Search') });
  const draw = () => {
    const s = search.value.trim().toLowerCase();
    const shown = games.filter((g) => !s || (g.title + ' ' + g.id).toLowerCase().includes(s));
    grid.replaceChildren(...(shown.length ? shown.map((g) => el('a', { class: 'tile', href: '#game/' + g.id },
      icon(g), el('div', { class: 'name' }, g.title || g.id), el('div', { class: 'sub' }, [t(g.form), g.version].filter(Boolean).join(' · ')))) :
      [el('div', { class: 'dim' }, t('No games.'))]));
  };
  search.addEventListener('input', draw);
  draw();
  page(el('div', { class: 'row spread' }, el('h1', {}, t('Library')), search), grid);
}

async function gamePage(id, tab = 'settings') {
  const info = await api('game', { id });
  const g = info.game;
  const tabs = ['settings', 'patches', 'logs', 'saves'];
  const names = { settings: t('Settings'), patches: t('Patches'), logs: t('Logs'), saves: t('Saves') };
  const body = el('div');
  const bar = el('div', { class: 'tabs' }, tabs.map((k) => el('button', { class: k === tab ? 'on' : '', onclick: () => (location.hash = '#game/' + id + '/' + k) }, names[k])));
  const head = el('div', { class: 'row' },
    el('div', { class: 'tile', style: null }, icon(g)),
    el('div', {}, el('h1', {}, g.title || id),
      el('div', { class: 'dim' }, [id, t(g.form), g.version && t('version') + ' ' + g.version, g.size && size(g.size), g.starts && t('starts with') + ' ' + t(g.starts)].filter(Boolean).join(' · ')),
      g.title ? null : el('div', { class: 'warn' }, t('Not on the shelf (no game of this id is listed).')),
      el('div', { class: 'dim' }, t('Folder') + ': ' + info.folder)));
  head.firstChild.style.width = '110px';
  page(el('a', { href: '#games', class: 'dim' }, '← ' + t('Library')), head, bar, body);
  if (tab === 'settings') settingsTab(body, id, info);
  if (tab === 'patches') patchesTab(body, id, info);
  if (tab === 'logs') logsTab(body, id, info);
  if (tab === 'saves') savesTab(body, id, info);
}

function settingsTab(body, id, info) {
  const now = new Map(info.cfg);
  const wanted = new Map(info.cfg);
  const known = new Set(info.options.map((o) => o.key));
  const saveBtn = el('button', { class: 'primary', disabled: true }, t('Save'));
  const mark = (row, key) => {
    row.classList.toggle('changed', (wanted.get(key) || '') !== (now.get(key) || ''));
    saveBtn.disabled = [...new Set([...wanted.keys(), ...now.keys()])].every((k) => (wanted.get(k) || '') === (now.get(k) || ''));
  };
  const list = el('div', { class: 'card' });
  let group = null;
  for (const o of info.options) {
    if (o.group !== group) { group = o.group; list.append(el('h2', {}, t(o.group))); }
    const row = el('div', { class: 'setting' });
    let input;
    const value = now.get(o.key) || '';
    if (o.values.length) {
      input = el('select', {}, o.values.map((v, k) => el('option', { value: v, selected: v === value }, t(o.shown[k]) || v || t('Default'))));
      if (!o.values.includes(value)) input.prepend(el('option', { value, selected: true }, value));
    } else {
      input = el('input', { type: 'text', value, placeholder: t('Default') });
    }
    input.addEventListener('input', () => { wanted.set(o.key, input.value); mark(row, o.key); });
    input.addEventListener('change', () => { wanted.set(o.key, input.value); mark(row, o.key); });
    row.append(el('div', { class: 'key' }, t(o.label), el('code', {}, o.key)), input, el('div', { class: 'help' }, tx(o.help)));
    list.append(row);
  }
  // (the keys of game.cfg the menu offers no row for: kept, and changed as text)
  const others = el('div', { class: 'card' }, el('h2', {}, t('Other settings')));
  const otherRow = (key) => {
    const row = el('div', { class: 'setting' });
    const input = el('input', { type: 'text', value: now.get(key) || wanted.get(key) || '' });
    input.addEventListener('input', () => { wanted.set(key, input.value); mark(row, key); });
    row.append(el('div', { class: 'key' }, el('code', {}, key)), el('div', { class: 'row' }, input,
      el('button', { class: 'ghost danger', onclick: () => { wanted.set(key, ''); input.value = ''; mark(row, key); } }, t('Remove'))));
    return row;
  };
  for (const [k] of info.cfg) if (!known.has(k)) others.append(otherRow(k));
  const newKey = el('input', { type: 'text', placeholder: t('key') });
  const newValue = el('input', { type: 'text', placeholder: t('value') });
  others.append(el('div', { class: 'row' }, t('Add a setting') + ':', newKey, '=', newValue, el('button', {
    onclick: () => {
      const k = newKey.value.trim();
      if (!k || /[=\s#]/.test(k)) return;
      wanted.set(k, newValue.value.trim());
      const row = otherRow(k);
      others.insertBefore(row, others.lastChild);
      mark(row, k);
      newKey.value = newValue.value = '';
    },
  }, t('Add'))));
  saveBtn.addEventListener('click', async () => {
    const form = {};
    for (const k of new Set([...wanted.keys(), ...now.keys()])) if ((wanted.get(k) || '') !== (now.get(k) || '')) form['set.' + k] = wanted.get(k) || '';
    try {
      await api('game/cfg', { id }, { method: 'POST', form });
      toast(t('Saved') + '. ' + t('Changes count from the game\'s next start.'));
      gamePage(id, 'settings');
    } catch (e) { toast(t('Error') + ': ' + t(e.message), true); }
  });
  body.replaceChildren(el('div', { class: 'row spread' }, el('div', { class: 'dim' }, t('Changes count from the game\'s next start.')), saveBtn), list, others);
}

function patchesTab(body, id, info) {
  const rows = info.patches.leng)NX2WEB"
R"NX2WEB(th ? el('table', {}, info.patches.map((p) => {
    const state = p.on && p.off ? t('Some on') : p.on ? t('On') : t('Off');
    return el('tr', {},
      el('td', {}, el('strong', {}, p.name || '(exefs_patches/)'), p.group ? el('span', { class: 'pill' }, p.group) : null),
      el('td', { class: p.on ? 'ok' : 'dim' }, state),
      el('td', { class: 'num' }, el('button', {
        onclick: async () => {
          try { await api('game/patch', { id, folder: p.name, on: p.on ? 0 : 1 }, { method: 'POST' }); gamePage(id, 'patches'); }
          catch (e) { toast(t(e.message), true); }
        },
      }, p.on ? t('Off') : t('On'))));
  })) : el('div', { class: 'dim' }, t('No patches yet.'));
  const folder = el('input', { type: 'text', placeholder: t('Folder name') });
  const file = el('input', { type: 'file', accept: '.ips,.ips32,.pchtxt', multiple: true });
  const send = el('button', {
    class: 'primary', onclick: async () => {
      const name = folder.value.trim() || (file.files[0] && file.files[0].name.replace(/\.[^.]+$/, ''));
      if (!name || !file.files.length) return;
      try {
        for (const f of file.files) await api('game/patchfile', { id, folder: name, name: f.name }, { method: 'PUT', body: f });
        toast(t('Saved') + '. ' + t('Changes count from the game\'s next start.'));
        gamePage(id, 'patches');
      } catch (e) { toast(t(e.message), true); }
    },
  }, t('Send'));
  body.replaceChildren(el('div', { class: 'card' }, rows),
    el('div', { class: 'card' }, el('h2', {}, t('Send a patch (.ips, .ips32, .pchtxt)')), el('div', { class: 'row' }, folder, file, send)));
}

function logsTab(body, id, info) {
  const view = el('pre', { class: 'log', hidden: true });
  const debug = el('button', {
    onclick: async () => {
      try { await api('game/debug', { id, on: info.debug ? 0 : 1 }, { method: 'POST' }); gamePage(id, 'logs'); }
      catch (e) { toast(t(e.message), true); }
    },
  }, info.debug ? t('Off') : t('On'));
  const rows = info.logs.length ? el('table', {}, info.logs.map((l) => el('tr', {},
    el('td', {}, el('strong', {}, l.name)), el('td', { class: 'dim' }, when(l.when)), el('td', { class: 'num' }, size(l.size)),
    el('td', { class: 'num' },
      el('button', {
        onclick: async () => {
          const res = await fetch('/api/game/log?' + q({ id, name: l.name }), { headers: l.size > 2 ** 21 ? { Range: 'bytes=-2097152' } : {} });
          view.textContent = await res.text();
          view.hidden = false;
          if (l.name !== 'crash.txt') view.scrollTop = view.scrollHeight;
        },
      }, t('View')), ' ',
      el('a', { class: 'button', href: '/api/game/log?' + q({ id, name: l.name, dl: 1 }) }, t('Download'))))))
    : el('div', { class: 'dim' }, t('No logs yet: start the game once.'));
  body.replaceChildren(
    el('div', { class: 'card row spread' }, el('div', {}, el('strong', {}, t('Detailed log') + ': '), info.debug ? t('On') : t('Off'),
      el('div', { class: 'dim' }, t('Logs every system call, for reports. Slows down loading.'))), debug),
    el('div', { class: 'card' }, rows), view);
}

function savesTab(body, id, info) {
  body.replaceChildren(el('div', { class: 'card' }, info.slots.length ? el('table', {}, info.slots.map((s) => el('tr', {},
    el('td', {}, el('strong', {}, s)),
    el('td', { class: 'num' }, el('a', { class: 'button', href: '/api/game/slot.zip?' + q({ id, slot: s }) }, t('Download as .zip'))))))
    : el('div', { class: 'dim' }, t('No saves on the card.'))));
}

// ---- send games

const PART = 4294901760;    // (a FAT32 card's parts: web.cpp's kFat32Part)
const PIECE = 8 * 2 ** 20;  // (one request)
const queue = [];
let sending = false;
let home = null;

async function sendPage() {
  home = await api('home');
  const pick = el('input', { type: 'file', multiple: true, accept: '.nsp,.xci,.nup', hidden: true });
  const drop = el('div', { class: 'drop' }, t('Drop NUP, NSP or XCI files here, or') + ' ', el('a', { href: '#', onclick: (e) => { e.preventDefault(); pick.click(); } }, t('choose them')), '.');
  const add = (files) => { for (const f of files) queue.push({ file: f, state: 'Waiting', done: 0, dir: home.games_folder }); drawQueue(); run(); };
  pick.addEventListener('change', () => add(pick.files));
  drop.addEventListener('dragover', (e) => { e.preventDefault(); drop.classList.add('over'); });
  drop.addEventListener('dragleave', () => drop.classList.remove('over'));
  drop.addEventListener('drop', (e) => { e.preventDefault(); drop.classList.remove('over'); add(e.dataTransfer.files); });
  page(el('h1', {}, t('Send games')),
    el('div', { class: 'card' }, drop, pick,
      el('p', { class: 'dim' }, t('They go to') + ' ' + home.games_folder + ' (' + size(home.free) + ' ' + t('free of') + ' ' + size(home.total) + '). ' +
        (home.fs === 'fat32' ? t('On a FAT32 card a file of 4 GB or more is sent in parts (.001, .002...).') + ' ' : '') +
        t('A send cut short goes on from where it was: send the same file again.') + ' ' + t('The menu looks for games again by itself.'))),
    el('div', { class: 'card queue', id: 'queue', hidden: !queue.length }));
  drawQueue();
}

function drawQueue() {
  const box = $('#queue');
  if (!box) return;
  box.hidden = !queue.length;
  box.replaceChildren(...queue.map((j) => {
    const bar = el('div', { class: 'bar' }, el('div'));
    j.bar = bar.firstChild;
    j.line = el('span', { class: j.state === 'Failed' ? 'bad' : j.state === 'Done' ? 'ok' : 'dim' });
    tick(j);
    return el('div', { class: 'item' },
      el('div', { class: 'row spread' }, el('strong', {}, j.file.name), j.line,
        j.state === 'Sending' || j.state === 'Waiting' ? el('button', { class: 'ghost', onclick: () => { j.stop = true; if (j.abort) j.abort.abort(); j.state = 'Stopped'; drawQueue(); } }, t('Stop')) : null),
      bar);
  }));
}

// A job's bar and line brought up to date in place (drawQueue makes them): many times a second while a piece is on its way.
function tick(j) {
  if (!j.bar) return;
  j.bar.style.width = ((j.done / j.file.size) * 100 || 0).toFixed(1) + '%';
  j.line.textContent = t(j.state) + (j.state === 'Sending' ? ' · ' + size(j.done) + ' / ' + size(j.file.size) + (j.speed ? ' · ' + size(j.speed) + '/s' : '') : '') +
    (j.why ? ': ' + t(j.why) : '');
}

// A piece sent with how much of it is out so far (fetch tells nothing until its answer): as api() with any, for a PUT.
function putPiece(call, args, body, signal, progress) {
  return new Promise((resolve, reject) => {
    const x = new XMLHttpRequest();
    x.open('PUT', '/api/' + call + '?' + q(args));
    x.setRequestHeader('X-Nx2', '1');
    x.responseType = 'text';
    x.upload.onprogress = (e) => progress(e.loaded);
    x.onload = () => {
      if (x.status === 401) { showLogin(); reject(new Error(t('Log in'))); return; }
      let data = {};
      try { data = JSON.parse(x.responseText); } catch { /* (no JSON: the status says it) */ }
      resolve({ status: x.status, data });
    };
    x.onerror = () => reject(new Error(t('The network was lost')));
    x.onabort = () => reject(new DOMException('stopped', 'AbortError'));
    signal.addEventListener('abort', () => x.abort());
    x.send(body);
  });
}

async function run() {
  if (sending) return;
  sending = true;
  try {
    for (let j; (j = queue.find((x) => x.state === 'Waiting'));) await sendOne(j);
  } finally { sending = false; }
}

async function sendOne(j) {
  j.state = 'Sending';
  drawQueue();
  const f = j.file;
  // (cut in parts only on a FAT32 card, and only past what one part holds: the server takes up to PART there. Elsewhere one
  // part is the whole file, however large: on 26-12-2026 an 8.2 GB file sent to an exFAT card stopped at PART, as "Done")
  const parts = home.fs === 'fat32' && f.size > PART ? Math.ceil(f.size / PART) : 1;
  const step = parts > 1 ? PART : f.size;
  // (the speed from the last few seconds sent, not from the start: it follows the network as it is now)
  const )NX2WEB"
R"NX2WEB(samples = [];
  const measure = (at) => {
    const now = Date.now();
    samples.push([now, at]);
    while (samples.length > 2 && now - samples[0][0] > 3000) samples.shift();
    const [t0, a0] = samples[0];
    if (now - t0 >= 500) j.speed = (at - a0) / ((now - t0) / 1000);
  };
  let shown = 0;
  try {
    for (let p = 0; p < parts; p++) {
      const name = parts > 1 ? f.name + '.' + String(p + 1).padStart(3, '0') : f.name;
      const path = j.dir.replace(/\/$/, '') + '/' + name;
      const from = p * step, total = Math.min(f.size, from + step) - from;
      const st = await api('upload', { path });
      let have = st.done ? total : st.have;
      j.done = from + have;
      while (have < total) {
        if (j.stop) return;
        j.abort = new AbortController();
        const piece = f.slice(from + have, from + Math.min(total, have + PIECE));
        const at = from + have;
        const r = await putPiece('upload', { path, offset: have, total }, piece, j.abort.signal, (out) => {
          j.done = at + out;
          measure(j.done);
          if (Date.now() - shown > 150) { shown = Date.now(); tick(j); }
        });
        if (r.status === 409 && r.data.have !== undefined) { have = r.data.have; j.done = from + have; samples.length = 0; continue; }
        if (r.status !== 200) throw new Error(r.data.error || r.status);
        have = r.data.have;
        j.done = from + have;
        measure(j.done);
        tick(j);
      }
    }
    j.state = 'Done';
  } catch (e) {
    if (!j.stop) { j.state = 'Failed'; j.why = e.message; }
  }
  drawQueue();
}

// ---- the card's files

async function filesPage(path = '/') {
  const list = await api('files', { path });
  const join = (name) => (list.path === '/' ? '' : list.path) + '/' + name;
  const crumbs = el('div', { class: 'crumbs' }, el('a', { href: '#files' }, 'sd:/'));
  let at = '';
  for (const part of list.path.split('/').filter(Boolean)) {
    at += '/' + part;
    crumbs.append(el('a', { href: '#files' + encodeURI(at) }, part), ' / ');
  }
  const upload = el('input', { type: 'file', multiple: true, hidden: true });
  upload.addEventListener('change', async () => {
    for (const f of upload.files) {
      const job = { file: f, state: 'Waiting', done: 0, dir: list.path };
      queue.push(job);
      home = home || (await api('home'));
      await sendOne(job);
      if (job.state !== 'Done') toast(f.name + ': ' + t(job.why || job.state), true);
    }
    filesPage(list.path);
  });
  const rows = list.items.map((i) => el('tr', { class: i.folder ? 'click' : '', onclick: i.folder ? () => (location.hash = '#files' + encodeURI(join(i.name))) : null },
    el('td', {}, i.folder ? '📁 ' : '📄 ', i.name), el('td', { class: 'num dim' }, i.folder ? '' : size(i.size)),
    el('td', { class: 'num dim' }, when(i.when)),
    el('td', { class: 'num', onclick: (e) => e.stopPropagation() },
      i.folder ? null : el('a', { class: 'button', href: '/api/file?' + q({ path: join(i.name) }) }, t('Download')), ' ',
      el('button', { class: 'ghost', onclick: async () => {
        const to = prompt(t('New name'), i.name);
        if (!to || to === i.name || /[/\\:]/.test(to)) return;
        try { await api('rename', { from: join(i.name), to: join(to) }, { method: 'POST' }); filesPage(list.path); } catch (e) { toast(t(e.message), true); }
      } }, t('Rename')), ' ',
      el('button', { class: 'ghost danger', onclick: async () => {
        if (!confirm(i.name + '\n' + t('Delete it? This can\'t be undone.')) || (i.folder && !confirm(t('Sure? It is deleted for good.')))) return;
        try { await api('delete', { path: join(i.name) }, { method: 'POST' }); filesPage(list.path); } catch (e) { toast(t(e.message), true); }
      } }, t('Delete')))));
  page(el('div', { class: 'row spread' }, el('h1', {}, t('Files')), el('div', { class: 'row' },
      el('button', { onclick: async () => {
        const name = prompt(t('New folder'));
        if (!name || /[/\\:]/.test(name)) return;
        try { await api('mkdir', { path: join(name) }, { method: 'POST' }); filesPage(list.path); } catch (e) { toast(t(e.message), true); }
      } }, t('New folder')),
      el('button', { onclick: () => upload.click() }, t('Upload files')), upload)),
    el('div', { class: 'card' }, crumbs, rows.length ? el('table', {}, el('tr', {}, el('th', {}, t('Name')), el('th', { class: 'num' }, t('Size')), el('th', { class: 'num' }, t('Changed')), el('th')), rows)
      : el('div', { class: 'dim' }, t('Empty folder.'))));
}

// ---------------------------------------------------------------------------------------------- where the page is

async function route() {
  const hash = decodeURIComponent(location.hash.slice(1)) || 'home';
  const [name, ...rest] = hash.split('/');
  $('#top').hidden = false;
  for (const a of document.querySelectorAll('nav a')) a.classList.toggle('on', a.getAttribute('href') === '#' + (name === 'game' ? 'games' : name));
  try {
    if (name === 'games') await gamesPage();
    else if (name === 'game') await gamePage(rest[0], rest[1]);
    else if (name === 'send') await sendPage();
    else if (name === 'files') await filesPage('/' + rest.join('/'));
    else await homePage();
  } catch (e) {
    if ($('#top').hidden) return;  // (the login is shown)
    page(el('div', { class: 'card bad' }, t('Error') + ': ' + e.message));
  }
}

function translateStatic() {
  document.documentElement.lang = lang;
  for (const e of document.querySelectorAll('[data-i18n]')) e.textContent = t(e.dataset.i18n);
  $('#lang').value = lang;
}

document.addEventListener('DOMContentLoaded', async () => {
  translateStatic();
  $('#lang').addEventListener('change', () => { lang = $('#lang').value; localStorage.setItem('nx2-lang', lang); translateStatic(); route(); });
  $('#logout').addEventListener('click', async () => { await api('logout', {}, { method: 'POST' }).catch(() => {}); toast(t('Logged out')); showLogin(); });
  window.addEventListener('hashchange', route);
  window.addEventListener('beforeunload', (e) => { if (queue.some((j) => j.state === 'Sending')) e.preventDefault(); });
  const hello = await api('hello').catch(() => ({}));
  if (hello.authed) route(); else showLogin();
});
)NX2WEB",
     46428},
    {"/app.css", "text/css; charset=utf-8",
R"NX2WEB(/* nx2-flow's web manager. No fonts or pictures from outside: the console's network has no internet. */
:root {
  --bg: #15171c; --panel: #1f232b; --line: #2e333d; --text: #e8eaee; --dim: #9aa1ad;
  --accent: #e60012; --accent2: #ff4d5b; --ok: #3ccf7a; --warn: #f2b53a; --bad: #ff5c5c;
  --radius: 10px;
  color-scheme: dark;
}
@media (prefers-color-scheme: light) {
  :root { --bg: #f3f4f7; --panel: #ffffff; --line: #dde0e6; --text: #1b1e24; --dim: #5c6370; color-scheme: light; }
}
* { box-sizing: border-box; }
[hidden] { display: none !important; }
html, body { margin: 0; background: var(--bg); color: var(--text); font: 15px/1.45 system-ui, -apple-system, "Segoe UI", Roboto, sans-serif; }
a { color: inherit; }
header { position: sticky; top: 0; z-index: 5; display: flex; align-items: center; gap: 18px; padding: 10px 18px;
  background: var(--panel); border-bottom: 1px solid var(--line); flex-wrap: wrap; }
.brand { font-weight: 700; letter-spacing: .5px; }
.brand::before { content: ""; display: inline-block; width: 10px; height: 10px; border-radius: 50%; background: var(--accent); margin-right: 8px; }
nav { display: flex; gap: 4px; flex-wrap: wrap; }
nav a { text-decoration: none; padding: 6px 12px; border-radius: 8px; color: var(--dim); }
nav a.on, nav a:hover { color: var(--text); background: var(--line); }
header .right { margin-left: auto; display: flex; gap: 8px; align-items: center; }
main { max-width: 1100px; margin: 0 auto; padding: 18px; }
h1 { font-size: 22px; margin: 4px 0 14px; }
h2 { font-size: 17px; margin: 22px 0 10px; }
.card { background: var(--panel); border: 1px solid var(--line); border-radius: var(--radius); padding: 14px 16px; margin-bottom: 14px; }
.grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(150px, 1fr)); gap: 12px; }
.tile { background: var(--panel); border: 1px solid var(--line); border-radius: var(--radius); padding: 10px; cursor: pointer; text-decoration: none; display: block; }
.tile:hover { border-color: var(--accent); }
.tile .pic { width: 100%; aspect-ratio: 1; border-radius: 8px; background: var(--line); object-fit: cover; display: block; }
.tile .pic.none { display: flex; align-items: center; justify-content: center; color: var(--dim); font-size: 30px; }
.tile .name { margin-top: 8px; font-weight: 600; font-size: 14px; overflow: hidden; text-overflow: ellipsis; display: -webkit-box; -webkit-line-clamp: 2; -webkit-box-orient: vertical; }
.tile .sub { color: var(--dim); font-size: 12px; }
.stats { display: grid; grid-template-columns: repeat(auto-fit, minmax(180px, 1fr)); gap: 12px; }
.stat .big { font-size: 24px; font-weight: 700; }
.stat .label { color: var(--dim); font-size: 13px; }
.bar { height: 8px; border-radius: 4px; background: var(--line); overflow: hidden; margin-top: 8px; }
.bar > div { height: 100%; background: var(--accent); width: 0; transition: width .2s; }
.dim { color: var(--dim); }
.bad { color: var(--bad); } .ok { color: var(--ok); } .warn { color: var(--warn); }
button, .button { font: inherit; padding: 7px 14px; border-radius: 8px; border: 1px solid var(--line); background: var(--line); color: var(--text); cursor: pointer; text-decoration: none; display: inline-block; }
button:hover, .button:hover { border-color: var(--dim); }
button.primary { background: var(--accent); border-color: var(--accent); color: #fff; }
button.primary:hover { background: var(--accent2); }
button.danger { color: var(--bad); }
button.ghost { background: transparent; }
button:disabled { opacity: .5; cursor: default; }
input[type=text], input[type=password], input[type=search], select, textarea { font: inherit; padding: 7px 10px; border-radius: 8px; border: 1px solid var(--line); background: var(--bg); color: var(--text); }
input[type=search] { width: 100%; max-width: 360px; }
.row { display: flex; gap: 10px; align-items: center; flex-wrap: wrap; }
.spread { justify-content: space-between; }
table { width: 100%; border-collapse: collapse; }
td, th { padding: 7px 8px; border-bottom: 1px solid var(--line); text-align: left; vertical-align: middle; }
th { color: var(--dim); font-weight: 500; font-size: 13px; }
td.num { text-align: right; white-space: nowrap; }
tr.click { cursor: pointer; } tr.click:hover td { background: var(--line); }
.tabs { display: flex; gap: 4px; border-bottom: 1px solid var(--line); margin-bottom: 14px; flex-wrap: wrap; }
.tabs button { background: transparent; border: none; border-bottom: 2px solid transparent; border-radius: 0; color: var(--dim); padding: 8px 12px; }
.tabs button.on { color: var(--text); border-bottom-color: var(--accent); }
.setting { display: grid; grid-template-columns: minmax(160px, 260px) 1fr; gap: 6px 14px; padding: 10px 0; border-bottom: 1px solid var(--line); }
.setting .help { grid-column: 2; color: var(--dim); font-size: 13px; }
.setting.changed .key::after { content: " •"; color: var(--warn); }
.key code { color: var(--dim); font-size: 12px; margin-left: 6px; }
pre.log { background: #0d0f13; color: #d6dae0; padding: 12px; border-radius: 8px; max-height: 65vh; overflow: auto; font-size: 12.5px; white-space: pre-wrap; word-break: break-all; }
.drop { border: 2px dashed var(--line); border-radius: var(--radius); padding: 38px 18px; text-align: center; color: var(--dim); }
.drop.over { border-color: var(--accent); color: var(--text); }
.queue .item { padding: 10px 0; border-bottom: 1px solid var(--line); }
.login { max-width: 360px; margin: 12vh auto; }
.login input { width: 100%; margin: 10px 0; }
.pill { display: inline-block; font-size: 12px; padding: 1px 8px; border-radius: 99px; background: var(--line); color: var(--dim); margin-left: 6px; }
#toast { position: fixed; bottom: 18px; left: 50%; transform: translateX(-50%); background: var(--panel); border: 1px solid var(--line); padding: 10px 16px; border-radius: 8px; box-shadow: 0 6px 24px #0006; z-index: 9; max-width: 90vw; }
#toast.error { border-color: var(--bad); }
.crumbs a { text-decoration: none; color: var(--dim); } .crumbs a:hover { color: var(--text); }
@media (max-width: 640px) { .setting { grid-template-columns: 1fr; } .setting .help { grid-column: 1; } main { padding: 12px; } }
)NX2WEB",
     6156},
};
} // namespace Web
