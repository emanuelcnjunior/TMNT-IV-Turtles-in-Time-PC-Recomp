# v1.0.3 — candidata / release candidate

## Português

A versão pública continua sendo a v1.0.2. Esta candidata traz a seleção de
controles SNES por instância SDL (#3), um ZIP Windows x64 ao lado do instalador
(#4) e metadados para recomp.board (#6). Linux permanece experimental.

Para o ZIP, extraia tudo em uma pasta nova, inicie
`TmntIvTurtlesInTimeSNESRecomp.exe` e, se solicitado, selecione sua ROM USA
sem cabeçalho de 1.048.576 bytes. A validação usa SHA-256. Preserve
`%LOCALAPPDATA%\TMNTIVRecomp` ao trocar a pasta do programa; quando
`RECOMPLAUNCHER_DATA` estiver definida (uso via RecompLauncher), a ROM importada,
configurações, mods e saves ficam diretamente nessa pasta gerenciada.
O catálogo em **Mods → Cheats** inclui 55 opções inicialmente desligadas.
Controles iguais compartilham perfil. Confira os números das instâncias
ao reiniciar. A instalação gerenciada pelo RecompLauncher aguarda validação.

## English

The public version remains v1.0.2. This candidate adds SDL instance selection
for SNES controllers (#3), a Windows x64 ZIP alongside Setup (#4) and
recomp.board metadata (#6). Linux remains experimental.

Extract the entire ZIP into a new folder. Start
`TmntIvTurtlesInTimeSNESRecomp.exe` and, if prompted, select your own
headerless 1,048,576-byte USA ROM. The application verifies SHA-256.
Keep `%LOCALAPPDATA%\TMNTIVRecomp` when replacing the program folder; when
`RECOMPLAUNCHER_DATA` is set (under RecompLauncher), the imported ROM, settings,
mods and saves are stored directly in that managed folder instead.
**Mods → Cheats** contains 55 options, all off by default. Identical pads
share a mapping profile. Check instance numbers after restarting.
Managed installation through RecompLauncher still needs verification.

## Artefatos previstos / Expected artifacts

- `TMNT-IV-Turtles-in-Time-PC-Setup-v1.0.3.exe`
- `TMNT-IV-Turtles-in-Time-PC-v1.0.3-windows-x86_64.zip`
- SHA-256 individual / separate `.sha256` files

Nenhum binário aprovado nesta rodada. No binaries approved in this round.

## Verificação / Verification

From the project root with submodules initialized, Python 3.12, curl,
jsonschema and ziglang 0.17.1, run the following on Windows.

```powershell
python tests/check_metadata.py
python tests/check_portable_stage.py
python tests/native_probes.py
```

The stage test uses placeholders for binaries and the actual cheat catalog.
Native probes run the mod resolver with simulated memory, stubbed host
services and a temporary user directory. See the [audit](../docs/V1.0.3-audit.md)
for remaining acceptance tests. For a playable build follow the
[installer guide](README.md). Never attach ROMs or user data to issue reports.
