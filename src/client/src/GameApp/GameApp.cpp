/* ------------------------------------------------------------------------------------ *
 *                                                                                      *
 * EPITECH PROJECT - Tue, Dec, 2024                                                     *
 * Title           - B-CPP-500-PAR-5-2-rtype-axel.londas                                *
 * Description     -                                                                    *
 *     GameApp                                                                          *
 *                                                                                      *
 * ------------------------------------------------------------------------------------ *
 *                                                                                      *
 *         ░        ░       ░░        ░        ░        ░░      ░░  ░░░░  ░             *
 *         ▒  ▒▒▒▒▒▒▒  ▒▒▒▒  ▒▒▒▒  ▒▒▒▒▒▒▒  ▒▒▒▒  ▒▒▒▒▒▒▒  ▒▒▒▒  ▒  ▒▒▒▒  ▒             *
 *         ▓      ▓▓▓       ▓▓▓▓▓  ▓▓▓▓▓▓▓  ▓▓▓▓      ▓▓▓  ▓▓▓▓▓▓▓        ▓             *
 *         █  ███████  ██████████  ███████  ████  ███████  ████  █  ████  █             *
 *         █        █  ███████        ████  ████        ██      ██  ████  █             *
 *                                                                                      *
 * ------------------------------------------------------------------------------------ */

#include "GameApp.hpp"
#include <iostream>
#include <functional>
#include "TextureHandler.hpp"
#include "OverlayElementTemplate.hpp"
#include "Parsing.hpp"
#include "ProtocolClient.hpp"
#include "Menu.hpp"
#include "Gameoverlay.hpp"
#include "Displayable.hpp"
#include "ServerCom.hpp"
#include "CRoomClient.hpp"
#include <memory>
#include <thread>
#include <sstream>

/** Vide par défaut : voir la déclaration dans GameApp.hpp. */
std::function<void()> GameApp::onRestart;

void initializeOverlayTexts(Gameoverlay& overlay, const sf::Vector2f& screenSize, const sf::Font& font);
void initializeOverlayElements(Gameoverlay& overlay, const sf::Vector2f& screenSize, sf::Texture *texturePilot);
bool initialiseTexture(TextureHandler& textureHandler);

namespace {
    // Free functions used by the class
    void HelloServer(NetworkClient &client) {
        auto message = ProtocolClient::serializeInput(RIGHT);
        // Send multiple times as an example
        for (int i = 0; i < 5; i++) {
            client.sendMessage(message);
        }
    }
} // end anonymous namespace

void GameApp::getInputs(NetworkClient &client) {
    if (sf::Keyboard::isKeyPressed(keyMap["LEFT"])) {
        auto message = ProtocolClient::serializeInput(LEFT);
        client.sendMessage(message);
    }
    if (sf::Keyboard::isKeyPressed(keyMap["RIGHT"])) {
        auto message = ProtocolClient::serializeInput(RIGHT);
        client.sendMessage(message);
    }
    if (sf::Keyboard::isKeyPressed(keyMap["UP"])) {
        auto message = ProtocolClient::serializeInput(UP);
        client.sendMessage(message);
    }
    if (sf::Keyboard::isKeyPressed(keyMap["DOWN"])) {
        auto message = ProtocolClient::serializeInput(DOWN);
        client.sendMessage(message);
    }
    if (sf::Keyboard::isKeyPressed(keyMap["SHOOT"])) {
        auto message = ProtocolClient::serializeInput(SHOOT);
        client.sendMessage(message);

        // Le bruitage part à la touche, pas au paquet : le serveur ne dit
        // pas au client qu'il a tiré, et attendre l'aller-retour rendrait
        // le tir mou. playSound s'auto-limite à un son toutes les 200 ms,
        // soit précisément la cadence de ShootCooldown — la touche
        // maintenue ne fait donc pas de rafale sonore.
        if (_music != nullptr) {
            _music->playSound("shoot", 0.4f);
        }
    }
}

GameApp::GameApp(int ac, char** av)
{
    // Parse arguments to set up network
    Parsing parser(ac, av);
    _clientSettings = parser.getClientSettings();
    unsigned short port = std::stoi(_clientSettings["port"]);

    _roomClient.emplace();
    _roomClient->connectToServer();

    // Parse arguments to set up key bindings
    std::ifstream inputFile("configuration_files/inputs.ini");
    std::string line;
    while (std::getline(inputFile, line)) {
        std::istringstream iss(line);
        std::string action, equal, key;
        if (!(iss >> action >> equal >> key)) {
            continue;
        }
        keyMap[action] = mapStringToKey(key);
    }

    // Font
    font.loadFromFile("asset/font/Retro_Gaming.ttf");

    // Window setup
    _virtualSize = {1920, 1080};
    _scaleFactor = 0.5f;
    _screenSize = _virtualSize * _scaleFactor;

    _window.create(sf::VideoMode(_screenSize.x, _screenSize.y), "R-Type Client");
    _window.setFramerateLimit(60);

    // View setup
    _view.setSize(_virtualSize);
    _view.setCenter(_virtualSize / 2.f);
    _window.setView(_view);

    // Initialize game state
    _state = ClientGameState::MENU;
    _gameStartInitialized = false;
    _fakeIterator = 0;

    // Initialize resources
    initializeResources(ac, av);
}

sf::Keyboard::Key GameApp::mapStringToKey(const std::string& key)
{
    if (key == "Z") return sf::Keyboard::Z;
    if (key == "Q") return sf::Keyboard::Q;
    if (key == "S") return sf::Keyboard::S;
    if (key == "D") return sf::Keyboard::D;
    if (key == "Space") return sf::Keyboard::Space;
    return sf::Keyboard::Unknown;
}

void GameApp::processInputs() {
    // La position de la souris est lue une seule fois par frame.
    //
    // sf::Mouse::getPosition est un aller-retour synchrone vers le serveur de
    // fenêtres. Avant, il y en avait deux par évènement traité — un ici, un
    // dans Menu::handleEvent. Une rafale d'évènements (touche maintenue,
    // souris déplacée) multipliait donc ces allers-retours au sein d'une même
    // frame, et c'est ce qui la faisait sauter dès qu'on jouait.
    _mousePosition = sf::Mouse::getPosition(_window);
    const sf::Vector2f worldMouse = _window.mapPixelToCoords(_mousePosition);

    // Poll events (menu, close window, etc.)
    sf::Event event;
    while (_window.pollEvent(event)) {
        _menu.handleEvent(event, worldMouse);
        if (event.type == sf::Event::Closed) {
            _window.close();
        }
    }

    // Send keyboard inputs to server
    // Uniquement en jeu : sur l'écran de fin, la socket vit encore mais
    // tirer n'aurait plus de sens — et le bruitage partirait quand même.
    if (_client && _state == ClientGameState::GAME) {
        getInputs(_client.value());
    }
}

void GameApp::update() {
    // Increment a fake iterator for demonstration
    _fakeIterator++;

    // Update overlay text
    if (_timeText_) {
        _timeText_->element.setString("Time\n " + std::to_string(_fakeIterator));
    }
    if (_scoreText_) {
        _scoreText_->element.setString("Score\n " + std::to_string(_fakeIterator));
    }

    // Check for new packets
    if (_serverCom) {
        // La file est vidée jusqu'au dernier paquet, et non lue au
        // compte-gouttes.
        //
        // Un seul paquet était consommé par image. Tant que le client tourne
        // plus vite que les vingt tics du serveur, cela suffit ; dès qu'il
        // ralentit — un onglet en arrière-plan, une image longue — les
        // paquets s'accumulent et le client se met à afficher un monde vieux
        // de plusieurs secondes, qu'il ne rattrape jamais. Le retard se voyait
        // comme un jeu qui saccade.
        std::optional<packet> received_pack;
        while (auto next = _serverCom->getPacket()) {
            received_pack = std::move(next);
        }
        if (received_pack.has_value()) {
            packet Input_pack = received_pack.value();
            // _PlayerLifeData.setLife(Input_pack.players);
            _PlayerData.MoveSprite(Input_pack.players, Input_pack.player_count);
            _PlayerBulletData.MoveSprite(Input_pack.player_bullets, Input_pack.player_bullet_count);
            _PlayerLaserData.MoveSprite(Input_pack.player_lasers, Input_pack.player_laser_count);
            _LaserCollectableData.MoveSprite(Input_pack.laser_collectables, Input_pack.laser_collectable_count);
            _HealthCollectableData.MoveSprite(Input_pack.health_collectables, Input_pack.health_collectable_count);

            _MobData.MoveSprite(Input_pack.enemies, Input_pack.enemy_count);
            _MobBulletData.MoveSprite(Input_pack.enemy_bullets, Input_pack.enemy_bullet_count);

            _TurretData.MoveSprite(Input_pack.turrets, Input_pack.turret_count);
            _TurretBulletData.MoveSprite(Input_pack.turret_bullets, Input_pack.turret_bullet_count);

            _BoulderData.MoveSprite(Input_pack.boulders, Input_pack.boulder_count);

            _BossData.MoveSprite(Input_pack.bosses, Input_pack.boss_count);
            _BossBulletData.MoveSprite(Input_pack.boss_bullets, Input_pack.boss_bullet_count);

            _worldText_->element.setString("World\n " + std::to_string(Input_pack.level));

            // Le tic qui suit la mort du joueur ne porte plus aucun vaisseau :
            // deaths_players_system a retiré l'entité, et le serveur envoie
            // encore un paquet avant de constater la défaite. Lire players[0]
            // sur un vecteur vide arrêtait net le client, exactement à
            // l'instant où l'on perdait.
            if (!Input_pack.players.empty()) {
                _hp = Input_pack.players[0].health;
            }

            // Ce paquet est le dernier : la boucle de partie s'arrête juste
            // après l'avoir émis. Sans le lire, le client restait sur la
            // dernière image, figé sur les points de vie qui lui restaient.
            if (_state == ClientGameState::GAME && Input_pack.outcome != PLAYING) {
                _outcome = Input_pack.outcome;
                _state = ClientGameState::GAME_OVER;

                auto &title = std::dynamic_pointer_cast<OverlayElementTemplate<sf::Text>>(_gameOver.at("Title"))->element;
                title.setString(_outcome == WON ? "VICTOIRE" : "GAME OVER");
                _gameOver.at("Title")->setColor(_outcome == WON ? sf::Color::Yellow : sf::Color::Red);

                if (_music != nullptr) {
                    _music->playSound("gameover");
                }
            }
        }
    }

    // Launch only once on GAME
    if (_state == ClientGameState::GAME && !_gameStartInitialized) {
        _gameStartInitialized = true;
        _music->changeMusic("asset/sound/main_theme.wav");
        if (_client) {
            HelloServer(_client.value());
        }
    }

    // Move menu or overlay if needed
    _menu.moveMenu(_state);

    // Overlay HOOK
    _overlay.useHook("DropDown");
    _overlay.useHook("ActualiseLife");
    _choosePlayer.useHook("DropDown");
    _selectLobby.useHook("DropDown");
    _selectLobby.useHook("RefreshText");
    _selectLobby.useHook("CreateLobby");
    _selectLobby.useHook("RefreshLobby");
    _selectLobby.useHook("LobbyInteraction");
    _choosePlayer.useHook("VideoPlayerSelection");
    // Flèches de survol : les hooks ne tournent que si on les appelle.
    _selectLobby.useHook("Arrow");
    _choosePlayer.useHook("Arrow");
    _options.useHook("Close");
    _options.useHook("DropDown");
    _options.useHook("HorizontalSliderMusic");
    _options.useHook("HorizontalSliderEffect");
    _options.useHook("ScaleValue");
    _gameOver.useHook("DropDown");
    _gameOver.useHook("Replay");
    _gameOver.useHook("Quit");
    _gameOver.useHook("Arrow");
}

void GameApp::clearEntities()
{
    for (Displayable *data : {&_PlayerData, &_PlayerBulletData, &_PlayerLaserData,
                              &_LaserCollectableData, &_HealthCollectableData,
                              &_MobData, &_MobBulletData, &_TurretData, &_TurretBulletData,
                              &_BoulderData, &_BossData, &_BossBulletData}) {
        data->clear();
    }
}

void GameApp::restartSession()
{
    // La session précédente est close des deux côtés : la socket est
    // relâchée, et avec elle les paquets encore en file. Les garder ferait
    // rejouer la fin de la partie précédente sur la suivante.
    _serverCom.reset();
    _client.reset();
    clearEntities();

    _outcome = PLAYING;
    _gameStartInitialized = false;
    _hp = 200;

    // La cible WebAssembly remonte ici son serveur embarqué.
    if (onRestart) {
        onRestart();
    }

    // Le panneau des salons refuse un second clic tant qu'il se croit déjà
    // utilisé : sans cela, choisir une session ne répondrait plus.
    _selectLobby._action_clicked = false;
    _state = ClientGameState::SELECT_LOBBY;
    refreshLobbies();

    if (_music != nullptr) {
        _music->changeMusic("asset/sound/menu_music.wav");
    }
}

void GameApp::render() {
    _window.clear(sf::Color::Black);

    _backGroundVideo->draw(_window);

    _PlayerLifeData.draw(_window);

    _PlayerData.draw(_window);
    _PlayerBulletData.draw(_window);
    _PlayerLaserData.draw(_window);
    _LaserCollectableData.draw(_window);
    _HealthCollectableData.draw(_window);

    _MobData.draw(_window);
    _MobBulletData.draw(_window);

    _TurretData.draw(_window);
    _TurretBulletData.draw(_window);

    _BoulderData.draw(_window);

    _BossData.draw(_window);
    _BossBulletData.draw(_window);


    _menu.draw(_window);
    _overlay.draw(_window);
    _options.draw(_window);
    _choosePlayer.draw(_window);
    _selectLobby.draw(_window);
    // En dernier : l'écran de fin passe au-dessus de tout le reste.
    _gameOver.draw(_window);

    _window.display();
}

void GameApp::tick() {
    if (!_roomClient->isConnected) {
        _roomClient->connectToServer();
    }
    processInputs();
    update();
    render();
}

void GameApp::run() {
    while (_window.isOpen()) {
        tick();
    }

    if (_ramboumVideo) {
        std::cout << "Closing video" << std::endl;
        _ramboumVideo->Close();
    }
    if (_kwangaVideo) {
        std::cout << "Closing video" << std::endl;
        _kwangaVideo->Close();
    }
    if (_evilDoctorVideo) {
        std::cout << "Closing video" << std::endl;
        _evilDoctorVideo->Close();
    }
    if (_flowerManVideo) {
        std::cout << "Closing video" << std::endl;
        _flowerManVideo->Close();
    }
    if (_backGroundVideo) {
        std::cout << "Closing video" << std::endl;
        _backGroundVideo->Close();
    }

    std::cout << "Closing client 1" << std::endl;
    //this->_serverCom.value().Close();
    std::cout << "Closing client 1.1" << std::endl;

}
