/**
 * Monta o que a API serve para uma versão do jogo: o manifesto com o SHA-256
 * de cada tabela. É a mesma função que o servidor de desenvolvimento usa, para
 * que o formato que o mod valida seja o que se testa.
 *
 *   pnpm manifest <pasta-com-as-tabelas> <versao> <revisao>
 *
 * Contrato: docs/API.md.
 */
import { createHash } from "node:crypto";
import { readFile, writeFile } from "node:fs/promises";
import path from "node:path";

/** Mesma lista de src/Data/DataSync.hpp (kDataFiles). */
export const DATA_FILES = [
  "pictos.json",
  "luminas.json",
  "weapons.json",
  "skills.json",
  "enemies.json",
  "formula.json",
] as const;

export interface Manifest {
  format: 1;
  version: string;
  revision: number;
  files: { name: string; sha256: string; size: number }[];
}

export async function buildManifest(
  dir: string,
  version: string,
  revision: number,
): Promise<Manifest> {
  if (!Number.isInteger(revision) || revision <= 0) {
    throw new Error("revision precisa ser um inteiro positivo");
  }
  const files = await Promise.all(
    DATA_FILES.map(async (name) => {
      const body = await readFile(path.join(dir, name));
      return {
        name,
        sha256: createHash("sha256").update(body).digest("hex"),
        size: body.length,
      };
    }),
  );
  return { format: 1, version, revision, files };
}

if (process.argv[1] && import.meta.url.endsWith(path.basename(process.argv[1]))) {
  const [dir, version, revision] = process.argv.slice(2);
  if (!dir || !version || !revision) {
    console.error("uso: pnpm manifest <pasta> <versao> <revisao>");
    process.exit(2);
  }
  const manifest = await buildManifest(dir, version, Number(revision));
  const out = path.join(dir, "manifest.json");
  await writeFile(out, JSON.stringify(manifest, null, 2) + "\n");
  console.log(`escrito ${out}`);
}
