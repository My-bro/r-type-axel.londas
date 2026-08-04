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

## État

```
15 / 20 fichiers du client compilent contre le shim, sans modification.
 5 / 20 échouent, tous sur asio.hpp — la couche réseau.
```

Deux `#include` manquants ont été ajoutés au passage (`<vector>` dans
MusicHandler, `<algorithm>` dans Video) : la libstdc++ les fournissait par
inclusion transitive, pas la libc++ d'Emscripten.

## Reste à faire

1. **Réseau simulé.** `NetworkClient` (asio UDP) et `ServerCom`
   (`std::thread`) n'ont pas d'équivalent navigateur. À remplacer par une
   simulation en processus produisant les mêmes `packet`.
2. **Boucle principale.** `GameApp::run` devient une fonction de frame passée
   à `emscripten_set_main_loop`.
3. **Assets.** 142 Mo aujourd'hui, dont 75 de son et 56 de vidéo. Les sprites
   ne pèsent que 1,6 Mo : le gameplay tient, le reste demande réencodage ou
   suppression.

## Compiler le shim

```bash
source ~/emsdk/emsdk_env.sh
em++ -std=c++23 -O2 -c wasm/src/sfml_sdl.cpp -o /tmp/sfml_sdl.o \
    -Iwasm/shims -sUSE_SDL=2 -sUSE_SDL_IMAGE=2 -sUSE_SDL_TTF=2 -sUSE_SDL_MIXER=2
```
