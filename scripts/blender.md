# O MCP blender (um Blender de verdade, sem janela)

O servidor oficial, do Blender Lab (o usuário, 2026-12-26: "Instala o mcp do blender"), com um Blender 5.3 só dele. O `blender-mcp` do PyPI é outro projeto, de terceiros. Serve para olhar, consertar e fotografar uma cena `.blend`, e para conferir o que a `owl::blend` leu.

- A primeira execução baixa e confere tudo (400 MB, uns 50 s), em `~/.local/share/owl-blender`; as outras levam 3 s. Só há Blender pronto para x86_64: no celular, instale um e diga onde está em `BLENDER_PATH`.
- A cena fica no Blender, que continua aberto em segundo plano entre uma chamada e outra. `scripts/blender-mcp.sh stop` o fecha, e o que não foi salvo se perde.
- `execute_blender_code` roda Python com o `bpy`; o que ficar em `result` (um dicionário) volta na resposta. O `get_python_api_docs` e o `search_api_docs` trazem a documentação da mesma versão.
- **Uma foto:** aponte uma câmera, use o `CYCLES` (não há placa de vídeo na nuvem), `render.filepath` e `bpy.ops.render.render(write_still=True)`. As ferramentas de captura de tela precisam de uma janela e não servem aqui.
- **Um `.blend` dos outros pode trazer Python.** O Blender não o roda sozinho, e assim fica: não ligue o auto-run.

**Se as ferramentas não aparecerem** (numa sessão com vários repositórios, o Claude Code não lê o `.mcp.json` de cada um):

```sh
scripts/blender-mcp.sh call                                  # as ferramentas
scripts/blender-mcp.sh call get_objects_summary
scripts/blender-mcp.sh call execute_blender_code - < x.json  # {"code": "…"}
```
