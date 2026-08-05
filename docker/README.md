# Déploiement du serveur

Pile Portainer pour héberger le serveur de jeu et le rendre joignable depuis
un navigateur.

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

## Déployer

Dans Portainer : **Stacks → Add stack → Repository**, en pointant sur ce
dépôt, branche `webassembly`, chemin `docker/stack.yml`.

En ligne de commande :

```bash
docker compose -f docker/stack.yml up -d --build
```

Le serveur n'est pas publié sur l'hôte : le relais l'atteint par le réseau
interne de la pile. Ouvrir l'UDP vers l'extérieur ne servirait à personne,
aucun client web ne sachant s'en servir.

## Ouvrir le pare-feu

Un seul port entrant :

```bash
ufw allow 8099/tcp
```

## Mettre derrière HTTPS

Une page servie en HTTPS ne peut pas ouvrir de WebSocket en clair : le
navigateur refuse le contenu mixte. Le portfolio étant sur Cloudflare, il
faut donc du `wss://`, ce qui suppose un reverse proxy avec certificat —
Traefik ou Caddy devant le relais, par exemple :

```
rtype.tondomaine.fr {
    reverse_proxy relay:8099
}
```

Sans cela, la démo en ligne ne fonctionnera que depuis une page en `http://`.

## Vérifier

```bash
curl http://5.135.148.107:8099/health          # doit répondre « ok »
docker compose -f docker/stack.yml logs -f relay
```

## Construction

Le serveur se construit en deux temps : l'image finale ne porte que le
binaire et ses bibliothèques d'exécution. Elle embarque tout de même les
bibliothèques X11, le serveur liant SFML — il sait afficher une fenêtre de
débogage — même lorsqu'il tourne sans écran.
