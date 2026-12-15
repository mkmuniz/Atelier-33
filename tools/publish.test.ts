import assert from "node:assert/strict";
import { createHash } from "node:crypto";
import { mkdtemp, writeFile } from "node:fs/promises";
import os from "node:os";
import path from "node:path";
import { test } from "node:test";

import { DATA_FILES, buildManifest } from "./publish.js";

test("manifesto traz sha256 e tamanho de cada tabela", async () => {
  const dir = await mkdtemp(path.join(os.tmpdir(), "e33-manifest-"));
  for (const name of DATA_FILES) {
    await writeFile(path.join(dir, name), `{"f":"${name}"}`);
  }
  const manifest = await buildManifest(dir, "1.5.0", 3);
  assert.equal(manifest.format, 1);
  assert.equal(manifest.revision, 3);
  assert.equal(manifest.files.length, DATA_FILES.length);
  const body = `{"f":"pictos.json"}`;
  const entry = manifest.files.find((f) => f.name === "pictos.json")!;
  assert.equal(entry.sha256, createHash("sha256").update(body).digest("hex"));
  assert.equal(entry.size, body.length);
});

test("revisao invalida e recusada", async () => {
  await assert.rejects(buildManifest("/nao-existe", "1.5.0", 0));
});
