/**
 * Servidor local que fala o contrato de docs/API.md, para testar o mod sem a
 * API de verdade. Serve uma pasta de tabelas como a versão pedida.
 *
 *   pnpm dev-api harness/sample/data/1.5.0 1.5.0
 *
 * Depois, no settings.json do mod: "api_url": "http://127.0.0.1:8787/v1".
 */
import { createServer } from "node:http";
import { readFile } from "node:fs/promises";
import path from "node:path";

import { DATA_FILES, buildManifest } from "./publish.js";

const [dir, version, port = "8787"] = process.argv.slice(2);
if (!dir || !version) {
  console.error("uso: pnpm dev-api <pasta-das-tabelas> <versao> [porta]");
  process.exit(2);
}

createServer(async (req, res) => {
  const match = /^\/v1\/versions\/([^/]+)\/([^/]+)$/.exec(req.url ?? "");
  if (req.method !== "GET" || !match || match[1] !== version) {
    res.writeHead(404).end();
    return;
  }
  const name = match[2]!;
  try {
    if (name === "manifest.json") {
      const manifest = await buildManifest(dir, version, 1);
      res.writeHead(200, { "content-type": "application/json" });
      res.end(JSON.stringify(manifest));
    } else if ((DATA_FILES as readonly string[]).includes(name)) {
      res.writeHead(200, { "content-type": "application/json" });
      res.end(await readFile(path.join(dir, name)));
    } else {
      res.writeHead(404).end();
    }
  } catch {
    res.writeHead(500).end();
  }
}).listen(Number(port), "127.0.0.1", () =>
  console.log(`dev-api em http://127.0.0.1:${port}/v1 (versao ${version})`),
);
