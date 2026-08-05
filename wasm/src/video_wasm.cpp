/*
** R-Type — cible WebAssembly
**
** Implémentation du shim Video : pilotage d'une balise <video> HTML posée
** au-dessus du canvas.
**
** Le positionnement se fait à chaque frame plutôt qu'une fois pour toutes :
** le canvas peut être redimensionné, déplacé par la mise en page, ou la page
** défiler. Recalculer coûte une lecture de getBoundingClientRect, ce qui est
** négligeable pour cinq éléments.
*/

#include <emscripten/emscripten.h>

#include <string>

#include "Video.hpp"

namespace {

/**
 * `asset/video/parsed/Ramboum_parsed` -> `Ramboum`.
 * Le shim ne lit pas les frames : il lui suffit du nom pour retrouver le
 * MP4 servi et le poster embarqué.
 */
std::string nameFromPath(const std::string &path)
{
    std::string name = path;

    const std::size_t slash = name.find_last_of('/');
    if (slash != std::string::npos)
        name = name.substr(slash + 1);

    const std::string suffix = "_parsed";
    if (name.size() > suffix.size() &&
        name.compare(name.size() - suffix.size(), suffix.size(), suffix) == 0)
        name = name.substr(0, name.size() - suffix.size());

    return name;
}

}

Video::Video(const std::string &path, SOUNDSTATUS sound, VIDEOSTATUS loop,
             SPAWNSTATUS, int, int)
    : _name(nameFromPath(path)),
      _loop(loop == VIDEOSTATUS::WITH_LOOP),
      _muted(sound == SOUNDSTATUS::SOUND_OFF)
{
    // Le poster donne au sprite les dimensions d'une frame, donc la même
    // hitbox qu'en natif.
    if (_poster->loadFromFile("asset/video/" + _name + ".jpg"))
        _sprite->setTexture(*_poster, true);
}

Video::~Video()
{
    Close();
}

void Video::ensureElement()
{
    if (_element >= 0)
        return;

    _element = EM_ASM_INT({
        var name = UTF8ToString($0);
        var store = (Module.__rtypeVideos = Module.__rtypeVideos || []);

        var el = document.createElement('video');
        // La base est surchargeable : le portfolio sert les vidéos ailleurs
        // que la page de test.
        var base = (typeof window !== 'undefined' && window.RTYPE_VIDEO_BASE)
            ? window.RTYPE_VIDEO_BASE : 'video/';
        el.src = base + name + '.mp4';
        el.loop = $1 !== 0;
        el.muted = $2 !== 0;
        el.playsInline = true;
        el.preload = 'metadata';
        el.style.position = 'fixed';
        el.style.objectFit = 'fill';
        el.style.pointerEvents = 'none';
        el.style.display = 'none';
        document.body.appendChild(el);

        store.push(el);
        return store.length - 1;
    }, _name.c_str(), _loop ? 1 : 0, _muted ? 1 : 0);
}

void Video::draw(sf::RenderWindow &window)
{
    ensureElement();

    const sf::Vector2f view = window.getView().getSize();
    const sf::FloatRect bounds = getGlobalBounds();

    // Un élément HTML n'est pas rogné par le canvas : il flotterait sur la
    // page. Les panneaux de l'interface étant garés hors champ quand ils ne
    // servent pas, on masque tout ce qui sort de la vue.
    const bool insideView = bounds.left + bounds.width > 0.f &&
                            bounds.top + bounds.height > 0.f &&
                            bounds.left < view.x && bounds.top < view.y;
    const bool showElement = _visible && insideView;

    // Une vidéo qui couvre presque toute la vue est un décor : elle passe
    // derrière le canvas, sans quoi elle masquerait l'interface dessinée
    // par-dessus. Les autres — aperçus de personnage — passent devant.
    const float coverage = (bounds.width * bounds.height) / (view.x * view.y);
    const bool backdrop = coverage > 0.8f;

    // Le canvas est mis à l'échelle par la page ; on convertit donc les
    // coordonnées monde en pixels CSS à partir de sa taille affichée.
    EM_ASM({
        var el = Module.__rtypeVideos && Module.__rtypeVideos[$0];
        if (!el || !Module.canvas) return;

        var rect = Module.canvas.getBoundingClientRect();
        var sx = rect.width / $5;
        var sy = rect.height / $6;

        el.style.left = (rect.left + $1 * sx) + 'px';
        el.style.top = (rect.top + $2 * sy) + 'px';
        el.style.width = ($3 * sx) + 'px';
        el.style.height = ($4 * sy) + 'px';
        el.style.display = $7 !== 0 ? 'block' : 'none';
        // Le canvas est en z-index 1 : 0 le met derrière, 2 devant.
        el.style.zIndex = $8 !== 0 ? '0' : '2';
    }, _element, bounds.left, bounds.top, bounds.width, bounds.height,
       view.x, view.y, showElement ? 1 : 0, backdrop ? 1 : 0);

    // La politique d'autoplay refuse la première lecture tant que la page
    // n'a pas été touchée. On la redemande donc tant qu'elle n'a pas pris :
    // au premier clic, elle passe, et l'appel cesse d'être fait.
    if (_playing && showElement) {
        EM_ASM({
            var el = Module.__rtypeVideos && Module.__rtypeVideos[$0];
            if (el && el.paused) {
                var promise = el.play();
                if (promise && promise.catch) promise.catch(function () {});
            }
        }, _element);
    }

    // Le poster couvre le temps de chargement, et sert de repli si la lecture
    // est refusée. Mais un décor passe *derrière* le canvas : continuer à l'y
    // dessiner masquait pour de bon la vidéo qu'il ne devait que remplacer —
    // le fond étoilé restait donc sur son image fixe, alors qu'il défilait
    // bel et bien dessous.
    //
    // Les aperçus de personnage, eux, passent devant le canvas : la vidéo y
    // recouvre le poster d'elle-même, et il n'y a rien à retirer.
    if (!(backdrop && showElement && isElementPlaying()))
        window.draw(*_sprite);
}

bool Video::isElementPlaying() const
{
    if (_element < 0)
        return false;

    return EM_ASM_INT({
        var el = Module.__rtypeVideos && Module.__rtypeVideos[$0];
        // readyState >= HAVE_CURRENT_DATA : il y a une image à montrer.
        return (el && !el.paused && el.readyState >= 2) ? 1 : 0;
    }, _element) != 0;
}

void Video::Play()
{
    ensureElement();
    _visible = true;
    _playing = true;

    EM_ASM({
        var el = Module.__rtypeVideos && Module.__rtypeVideos[$0];
        if (!el) return;
        // Une lecture refusée — politique d'autoplay — ne doit pas remonter
        // en exception jusqu'au jeu.
        var promise = el.play();
        if (promise && promise.catch) promise.catch(function () {});
    }, _element);
}

void Video::LaunchOnce()
{
    if (_playing)
        return;
    Play();
}

void Video::Stop()
{
    _playing = false;
    EM_ASM({
        var el = Module.__rtypeVideos && Module.__rtypeVideos[$0];
        if (el) { el.pause(); el.currentTime = 0; }
    }, _element);
}

void Video::RestartVideo()
{
    EM_ASM({
        var el = Module.__rtypeVideos && Module.__rtypeVideos[$0];
        if (el) el.currentTime = 0;
    }, _element);
    Play();
}

void Video::Close()
{
    _playing = false;
    _visible = false;

    if (_element < 0)
        return;

    EM_ASM({
        var store = Module.__rtypeVideos;
        var el = store && store[$0];
        if (!el) return;
        el.pause();
        if (el.parentNode) el.parentNode.removeChild(el);
        store[$0] = null;
    }, _element);

    _element = -1;
}
