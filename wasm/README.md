# Cible WebAssembly

Portage du client vers le navigateur, en remplaçant SFML par SDL2.

## Pourquoi SDL2 et pas SFML

Emscripten **livre SDL2 comme port officiel** (`-sUSE_SDL=2`) : l'équipe
Emscripten maintient une implémentation branchée sur les API du navigateur —
canvas WebGL pour le rendu, évènements DOM pour l'entrée, Web Audio pour le
son. On compile, ça tourne.

SFML n'a pas d'équivalent. Ses backends visent X11, Win32, Cocoa, OpenGL
desktop et OpenAL ; personne en amont ne maintient un backend navigateur.
Porter SFML reviendrait donc à écrire soi-même le travail déjà fait pour SDL2.

Trois contraintes s'y ajoutent :

- **La boucle principale.** Un navigateur ne peut pas être bloqué :
  `while (window.isOpen())` doit céder la place à `emscripten_set_main_loop`,
  appelé depuis `requestAnimationFrame`. `setFramerateLimit` de SFML fait un
  `sleep`, interdit sur le fil principal.
- **Les threads.** SFML en utilise pour le streaming audio ; en WASM ils
  exigent `SharedArrayBuffer` et des en-têtes COOP/COEP.
- **Les fichiers.** SFML fait du `fopen` synchrone ; SDL2 sous Emscripten
  s'articule avec le système de fichiers virtuel.

## La démarche

Le code de jeu n'est pas réécrit. `wasm/shims/SFML/` reproduit l'API que le
client utilise réellement — 22 types, une quarantaine de méthodes — et
`wasm/src/sfml_sdl.cpp` l'implémente sur SDL2. Les `#include <SFML/...>` du
client se résolvent vers le shim par simple priorité de chemin d'inclusion.

Correspondances notables :

| SFML                        | SDL2                                        |
| --------------------------- | ------------------------------------------- |
| `sf::View`                  | `SDL_RenderSetLogicalSize` — le client dessine en 1920×1080 affiché en 960×540, SDL fait la mise à l'échelle et la conversion pixel → monde |
| `sf::Texture`               | `SDL_Texture` tenu par `shared_ptr` : `TextureHandler` range des textures par valeur dans une `map`, le type doit rester copiable |
| `sf::Text`                  | `SDL_ttf`, avec la texture gardée en cache tant que chaîne, corps et police ne bougent pas |
| `sf::Music` / `sf::Sound`   | `Mix_Music` / `Mix_Chunk` |
| `isKeyPressed`              | `SDL_GetKeyboardState` — même modèle par scrutation |

## Le transport

Deux modes, choisis par la page avant qu'elle ne charge le module :

```js
window.RTYPE_RELAY = '';                          // local
window.RTYPE_RELAY = 'wss://rtype.exemple.fr';    // en ligne
```

**En local**, le serveur tourne dans le même module : il n'y a pas de réseau,
et le transport se réduit à deux files de datagrammes
(`wasm/shims/net_bus.hpp`).

**En ligne**, les datagrammes sortent par un lien WebSocket
(`wasm/shims/net_link.hpp`) vers le relais `docker/relay.js`, qui les recopie
vers la vraie socket du serveur hébergé. Un navigateur n'ouvrant ni socket UDP
ni socket TCP brute, c'est le seul chemin possible — et il ne coûte rien au
protocole, les octets passant tels quels.

`wasm/shims/asio.hpp` reproduit les neuf symboles d'asio et les sept méthodes
de socket que `NetworkClient.cpp` utilise, et aiguille vers l'un ou l'autre.
**Le protocole ne change pas d'un octet**, et `NetworkClient.cpp` compile sans
modification.

Trois composants ont un shim dédié, faute d'équivalent navigateur :

| Remplacé      | Pourquoi                                                                |
| ------------- | ----------------------------------------------------------------------- |
| `ServerCom`   | écoutait le socket sur un `std::thread` ; lit maintenant la file directement |
| `CRoomClient` | sockets TCP POSIX et `sleep_for(2s)` bloquants ; salon local unique, ou vrais salons par le relais |
| `Video`       | décodeur maison multi-thread sur 56 Mo de frames ; inerte, voir plus bas |

## Le serveur dans le module

`src/server` rejoint la compilation pour que le mode local ait une partie à
jouer. Le code de jeu est le même qu'en natif — mêmes composants, mêmes
systèmes, même protocole ; seule sa mise en marche change :

| Natif                                  | WebAssembly                                    |
| -------------------------------------- | ---------------------------------------------- |
| un `std::thread` par salon             | `LocalServer::tick()`, appelé depuis la frame  |
| `NetworkServer::receiveLoop` sur un fil | `NetworkServer::poll()`, un passage non bloquant |
| `sf::sleep` entre deux tics            | un accumulateur qui consomme le temps par tics de 20 Hz |

`Server::startGame` a donc été coupée en deux — `setupGame` puis `stepGame` —
comme `GameApp::run` l'avait été en `tick`. Les deux cibles appellent les
mêmes fonctions.

Cinq fichiers du serveur restent dehors : `Main.cpp` (un second `main`),
`Error/` et `Parsing/` (mêmes noms de classes que côté client, donc mêmes
symboles à l'édition de liens), `CRoomServer.cpp` et `ParsingTcp.cpp`
(sockets POSIX, doublons), `GameParsing.cpp` (yaml-cpp, que personne
n'appelle).

## État

Le client **joue**, dans les deux modes.

```
114 fichiers compilent              rtype.wasm   3,1 Mo
                                    rtype.js     186 Ko
                                    rtype.data   6,5 Mo
```

## Les cinématiques

`VideoComponent` décode des centaines de frames JPEG sur plusieurs threads,
synchronisées sur une piste MP3. Beau morceau en natif, intransposable ici :
`std::thread` exige SharedArrayBuffer et des en-têtes COOP/COEP, et les
cinématiques pèsent 56 Mo quand une balise `<video>` fait le même travail
pour une fraction de ça.

Le shim garde l'interface et ne fait rien : l'écran de sélection reste
navigable, sans ses aperçus animés. Les cinématiques se montrent à côté, en
`<video>`, hors du binaire.

## Corrections de portabilité

Trois choses que la libstdc++ pardonnait et que la libc++ d'Emscripten a
révélées : `<vector>` manquant dans MusicHandler, `<algorithm>` dans Video, et
`u_int16_t` — une graphie BSD — dans componantInitialisation.

## Compiler

```bash
source ~/emsdk/emsdk_env.sh
./wasm/pack-assets.sh      # 135 Mo -> 6,8 Mo
./wasm/build.sh            # -> wasm/build/rtype.{js,wasm,data}
```
