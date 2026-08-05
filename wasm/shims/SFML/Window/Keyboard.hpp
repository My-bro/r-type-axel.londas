/*
** R-Type — cible WebAssembly
**
** Remplace <SFML/Window/Keyboard.hpp>.
**
** SFML découpe ses en-têtes par classe ; le shim tient en un fichier par
** module. Ce renvoi existe pour les rares sources qui visent la classe
** directement — local_player_input_system, côté serveur.
*/

#ifndef WASM_SHIM_SFML_WINDOW_KEYBOARD_HPP_
    #define WASM_SHIM_SFML_WINDOW_KEYBOARD_HPP_

#include "../Window.hpp"

#endif /* !WASM_SHIM_SFML_WINDOW_KEYBOARD_HPP_ */
