# Déploiement du serveur

Pile Swarm, déployée par Portainer, pour héberger le serveur de jeu et le
rendre joignable depuis un navigateur.

## Ce que contient la pile

| Service  | Rôle                                                              |
| -------- | ----------------------------------------------------------------- |
| `server` | Le serveur R-Type. Salons en TCP sur 8080, parties en UDP 8090-8100 |
| `relay`  | Pont WebSocket, seul service exposé, sur 8099                      |

## Pourquoi un relais

Un navigateur ne dispose ni de socket UDP ni de socket TCP brute. Il ne peut
donc pas parler au serveur directement, quel que soit le pare-feu. Le relais
traduit — WebSocket d'un côté, socket réelle de l'autre — **sans toucher au
protocole** : les datagrammes passent tels quels, et le serveur ne sait pas
qu'il parle à un client web.

Le client indique sa cible dans la requête :

```
ws://5.135.148.107:8099/?tcp=8080     serveur de salons
ws://5.135.148.107:8099/?udp=8090     partie
```

Chaque connexion WebSocket ouvre sa propre socket sortante : deux joueurs
derrière la même adresse restent deux clients distincts pour le serveur.

Seuls les ports listés dans `ALLOWED_TCP` et `ALLOWED_UDP` sont routables —
le relais n'est pas un proxy ouvert.

## Une partie démarre à un joueur

Le serveur attendait exactement deux clients avant de monter la partie, dans
une boucle sans pause. Un joueur seul restait donc devant un décor vide, sans
mob ni tir, et un cœur tournait à 100 % pendant ce temps.

Il attend maintenant que la table soit pleine **ou** qu'un joueur patiente
depuis `Server::JOIN_GRACE_SECONDS` (quinze secondes) — le temps qu'un second
arrive, sans que le premier reste en plan. Le délai court à partir de
l'arrivée du premier joueur, pas de la création du salon.

## Les images

`docker stack deploy` **ignore `build:` sans rien dire** : en Swarm, une pile
tire des images, elle n'en construit pas. `.github/workflows/images.yml` s'en
charge à chaque poussée sur `webassembly` et publie sur GHCR :

```
ghcr.io/my-bro/rtype-server:latest
ghcr.io/my-bro/rtype-relay:latest
```

Le premier passage prend une dizaine de minutes — le serveur compile SFML
depuis les sources. Les suivants réutilisent le cache d'Actions.

Les paquets GHCR naissent privés. Le plus simple est de les passer en public
une fois publiés (*Packages → rtype-server → Package settings → Change
visibility*) ; sinon, il faut donner à Swarm un identifiant de registre et
déployer avec `--with-registry-auth`.

## Déployer

Dans Portainer : **Stacks → Add stack → Repository**, en pointant sur ce
dépôt, branche `webassembly`, chemin `docker/stack.yml`.

En ligne de commande, sur la machine :

```bash
docker stack deploy -c docker/stack.yml rtype
```

Le serveur n'est pas publié sur l'hôte : le relais l'atteint par le réseau
overlay de la pile. Ouvrir l'UDP vers l'extérieur ne servirait à personne,
aucun client web ne sachant s'en servir.

## Mettre derrière HTTPS — indispensable

Une page servie en HTTPS ne peut pas ouvrir de WebSocket en clair : le
navigateur refuse le contenu mixte. Le portfolio étant sur Cloudflare, la
démo en ligne **exige** du `wss://`, donc un nom et un certificat — une
adresse IP nue n'en aura jamais.

Traefik tourne déjà sur la machine, avec `proxy_net` et `myresolver` ; les
étiquettes de `stack.yml` reprennent celles de la pile `bazarbe.live` et sont
posées sous `deploy.labels`, seul endroit que Traefik regarde en Swarm.

Il ne reste donc que deux choses :

1. **Un enregistrement DNS** `rtype.bazarbe.live` → `5.135.148.107`.
2. **Le même nom dans la page de jeu**, à la constante `RELAY` de
   `public/rtype/index.html` du portfolio.

Si le nom doit changer, `RTYPE_HOST`, `TRAEFIK_NETWORK` et
`TRAEFIK_CERTRESOLVER` sont surchargeables depuis Portainer.

Tant que ce n'est pas fait, le bouton « En ligne » affiche « Serveur
injoignable » et propose de jouer en local — la page vérifie le relais avant
de télécharger les 13 Mo du moteur.

## Ouvrir le pare-feu

Rien à ouvrir pour le `wss://` : il passe par le 443 de Traefik, déjà ouvert.

Le port 8099 n'est publié que pour la mise au point en clair, et le
pare-feu le bloque aujourd'hui. Pour s'en servir :

```bash
ufw allow 8099/tcp
```

### Essayer avant d'avoir un nom

Le relais reste publié en clair sur 8099. Depuis une page en `http://`
(`npm run dev`, donc), on peut viser directement :

```
http://localhost:3000/rtype/index.html?mode=online&relay=ws://5.135.148.107:8099
```

Le paramètre `relay` n'est accepté que s'il commence par `ws://` ou `wss://`.

## Redémarrer tous les jours

`CRoomServer` prend un port dans sa liste à chaque session créée et ne le
rend jamais — même quand la partie est finie et que son fil s'est arrêté.
Après onze sessions, « Add a session » ne répond donc plus, et les salons
morts restent affichés.

Les ports finissent bien par revenir — une partie terminée rend le sien —,
mais un salon abandonné sans conclusion garde le sien jusqu'au redémarrage.
D'où un redémarrage quotidien, déclaré dans la pile :

```yaml
command: ["timeout", "86400", "/app/r-type_server"]
```

Le serveur s'arrête au bout de vingt-quatre heures, `restart_policy` le
relève, et tout repart d'une table propre. `timeout` vient de coreutils : il
est déjà dans l'image, rien à installer.

Ni cron sur l'hôte, ni `/var/run/docker.sock` montée dans un conteneur —
cette dernière solution, courante, revient à confier les droits root de la
machine à un service qui n'en a besoin que pour se redémarrer lui-même.

Le relais n'est pas concerné : il ne retient rien et rouvre ses ponts à la
demande.

### Viser une heure précise

Le compte à rebours part du dernier déploiement : l'heure du redémarrage
dérive donc au fil des semaines. Si un joueur se fait couper une partie,
une ligne de cron sur l'hôte cale l'arrêt sur une heure creuse :

```bash
echo '0 5 * * * root docker service update --force deploy-r-type-server_server >/dev/null 2>&1' > /etc/cron.d/rtype-restart
```

Le nom du service est celui de la pile suivi de `_server` ;
`docker service ls` donne les noms réels.

## Vérifier

```bash
curl https://rtype.bazarbe.live/health                  # doit répondre « ok »
docker service logs -f deploy-r-type-server_relay
docker service logs -f deploy-r-type-server_server
```

Le relais journalise chaque pont qu'il ouvre — `pont tcp ouvert vers
server:8080` quand un joueur entre dans les salons, `pont udp ouvert vers
server:8100` quand il rejoint une partie. Deux lignes qui disent que le
chemin complet fonctionne.

Le serveur, lui, annonce son écoute au démarrage puis chaque arrivée :
`Player 10.0.1.7:49955 joined on slot 2`. C'est le moyen le plus sûr de
vérifier qu'une image récente tourne — Swarm épingle `latest` à une
empreinte au déploiement, et un tag qui bouge ne le déplace pas :

```bash
docker service update --force --image ghcr.io/my-bro/rtype-server:latest \
    deploy-r-type-server_server
```

## Construction

Le serveur se construit en deux temps : l'image finale ne porte que le
binaire et ses bibliothèques d'exécution. Elle embarque tout de même les
bibliothèques X11, le serveur liant SFML — il sait afficher une fenêtre de
débogage — même lorsqu'il tourne sans écran.
