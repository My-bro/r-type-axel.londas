/*
 * Relais WebSocket vers le serveur de jeu.
 *
 * Un navigateur ne dispose ni de socket UDP ni de socket TCP brute : il ne
 * peut donc pas parler au serveur R-Type directement. Ce relais tient le rôle
 * de traducteur — WebSocket côté client, socket réelle côté serveur — sans
 * rien changer au protocole, les datagrammes passant tels quels.
 *
 * Le client indique ce qu'il veut joindre dans la requête :
 *
 *   ws://hôte:8099/?udp=8090     une partie
 *   ws://hôte:8099/?tcp=8080     le serveur de salons
 *
 * Chaque connexion WebSocket obtient sa propre socket sortante, si bien que
 * deux joueurs sur la même machine restent deux clients distincts pour le
 * serveur.
 */

import { createServer } from "node:http";
import { createSocket } from "node:dgram";
import { connect } from "node:net";
import { WebSocketServer } from "ws";

const PORT = Number(process.env.RELAY_PORT ?? 8099);
const TARGET = process.env.GAME_HOST ?? "127.0.0.1";

/** Ports que le relais accepte de joindre — rien d'autre n'est routable. */
const ALLOWED_UDP = new Set(
  (process.env.ALLOWED_UDP ?? "8090,8091,8092,8093,8094,8095,8096,8097,8098,8099,8100")
    .split(",")
    .map((port) => Number(port.trim())),
);
const ALLOWED_TCP = new Set(
  (process.env.ALLOWED_TCP ?? "8080").split(",").map((port) => Number(port.trim())),
);

const http = createServer((request, response) => {
  // Sonde de santé, pour que Portainer et le reverse proxy sachent à quoi
  // s'en tenir.
  if (request.url === "/health") {
    response.writeHead(200, { "content-type": "text/plain" });
    response.end("ok\n");
    return;
  }
  response.writeHead(426, { "content-type": "text/plain" });
  response.end("WebSocket attendu\n");
});

const wss = new WebSocketServer({ server: http });

wss.on("connection", (socket, request) => {
  const query = new URL(request.url ?? "/", "http://relay").searchParams;
  const udpPort = Number(query.get("udp"));
  const tcpPort = Number(query.get("tcp"));

  if (udpPort && ALLOWED_UDP.has(udpPort)) {
    bridgeUdp(socket, udpPort);
  } else if (tcpPort && ALLOWED_TCP.has(tcpPort)) {
    bridgeTcp(socket, tcpPort);
  } else {
    socket.close(1008, "port non autorisé");
  }
});

/** Une socket UDP par client : le serveur voit des expéditeurs distincts. */
function bridgeUdp(socket, port) {
  const udp = createSocket("udp4");
  let closed = false;

  const shutdown = () => {
    if (closed) return;
    closed = true;
    try { udp.close(); } catch { /* déjà fermée */ }
    if (socket.readyState === socket.OPEN) socket.close();
  };

  udp.on("message", (datagram) => {
    if (socket.readyState === socket.OPEN) socket.send(datagram);
  });
  udp.on("error", shutdown);

  socket.on("message", (data) => {
    if (closed) return;
    const buffer = Buffer.isBuffer(data) ? data : Buffer.from(data);
    udp.send(buffer, port, TARGET, (error) => {
      // Un datagramme perdu reste un datagramme perdu : on ne coupe pas la
      // session pour autant, c'est la sémantique d'UDP.
      if (error) console.error(`udp ${port}: ${error.message}`);
    });
  });

  socket.on("close", shutdown);
  socket.on("error", shutdown);
  console.log(`pont udp ouvert vers ${TARGET}:${port}`);
}

/** Le flux TCP est encadré : chaque message WebSocket est écrit tel quel. */
function bridgeTcp(socket, port) {
  const tcp = connect({ host: TARGET, port });
  let closed = false;

  const shutdown = () => {
    if (closed) return;
    closed = true;
    tcp.destroy();
    if (socket.readyState === socket.OPEN) socket.close();
  };

  tcp.on("data", (chunk) => {
    if (socket.readyState === socket.OPEN) socket.send(chunk);
  });
  tcp.on("error", (error) => {
    console.error(`tcp ${port}: ${error.message}`);
    shutdown();
  });
  tcp.on("close", shutdown);

  socket.on("message", (data) => {
    if (!closed) tcp.write(Buffer.isBuffer(data) ? data : Buffer.from(data));
  });
  socket.on("close", shutdown);
  socket.on("error", shutdown);
  console.log(`pont tcp ouvert vers ${TARGET}:${port}`);
}

http.listen(PORT, () => {
  console.log(`relais à l'écoute sur :${PORT}, cible ${TARGET}`);
});
