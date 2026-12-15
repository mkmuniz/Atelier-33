# API das tabelas do jogo

O mod baixa as tabelas (pictos, luminas, armas, skills, inimigos e a fórmula) de
uma API pública em vez de depender do que veio no zip. Assim um patch do jogo
vira uma atualização de dados, não uma nova versão do mod.

O mod só faz `GET`. Não envia nada do usuário: nem build, nem identificador.

## Configuração do mod (`settings.json`)

| Campo | Padrão | Efeito |
|---|---|---|
| `api_url` | `""` | Base da API, ex. `https://api.exemplo.com/v1`. Vazio = só os dados locais |
| `auto_update` | `true` | Baixar ao abrir o jogo |
| `data_version` | `"1.5.0"` | Versão do jogo cujas tabelas usar |

`api_url` precisa ser `https`. `http` só vale para `127.0.0.1`/`localhost`
(servidor de desenvolvimento).

## Endpoints

```
GET {api_url}/versions/{version}/manifest.json
GET {api_url}/versions/{version}/{pictos|luminas|weapons|skills|enemies|formula}.json
```

`404` no manifesto = a API não tem essa versão do jogo.

### Manifesto

```json
{
  "format": 1,
  "version": "1.5.0",
  "revision": 3,
  "files": [
    { "name": "pictos.json", "sha256": "<64 hex>", "size": 18234 }
  ]
}
```

- `version` tem de ser igual à pedida; senão o mod recusa (não mistura versões).
- `revision` sobe a cada correção dos dados da mesma versão do jogo. Igual à do
  cache = nada é baixado além do manifesto.
- `files` tem de listar as **seis** tabelas. `size` é opcional; `sha256` não.
- Tabelas: mesmo formato que `tools/extract.ts` gera (`{"pictos": [...]}` etc.).

## O que o mod faz com a resposta

1. Baixa as seis tabelas para `cache/{version}.staging/`, conferindo tamanho e SHA-256.
2. Carrega tudo de verdade (precisa ter pictos e skills). Falhou = descarta.
3. Só então troca `cache/{version}/` pela nova pasta, de uma vez.
4. Recarrega na hora se nenhuma busca estiver rodando; senão, ao terminar.

Qualquer falha (sem rede, 404, hash errado, tabela vazia) mantém o cache
anterior; sem cache, vale a pasta `data/{version}/` do zip. O overlay abre sem
esperar a rede: o download roda em outra thread.

## Publicar

```sh
pnpm extract --dump <exports do FModel> --version 1.5.0   # gera as tabelas
pnpm manifest <pasta-das-tabelas> 1.5.0 <revision>        # gera manifest.json
```

Servir a pasta em `/v1/versions/1.5.0/` (qualquer host estático serve).

## Testar sem a API

```sh
pnpm dev-api harness/sample/data/1.5.0 1.5.0   # http://127.0.0.1:8787/v1
```

e em `settings.json`: `"api_url": "http://127.0.0.1:8787/v1"`.
