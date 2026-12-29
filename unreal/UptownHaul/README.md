# Uptown Haul (Unreal Engine 5.6)

Você entrega gado, e depois uma casa inteira, na cidade que fica **acima** da sua cabeça. O mundo é o lado de dentro de um cilindro de 320 m que gira, e a gravidade vem só desse giro.

- **A favor do giro** você pesa até o dobro, e a ponte de corda não aguenta.
- **Contra o giro** você fica leve. Perto de 120 km/h as vacas flutuam e o freio quase não funciona.
- **Perto do eixo** quase não há peso: a casa de US$ 500.000 levanta da carreta e só as cintas seguram.

## Abrir

Precisa de Unreal Engine **5.6** e, no Windows, Visual Studio 2022 com "Desenvolvimento de jogos com C++".

1. Clique duas vezes em `UptownHaul.uproject` e aceite compilar os módulos.
2. Na primeira abertura o projeto monta sozinho modelos, texturas, materiais, sons e o mapa (`Content/Python/uptown_setup.py`). Espere os shaders.
3. Aperte **Play**, depois **Enter**.

Se algo faltar na tela: Tools > Execute Python Script > `Content/Python/uptown_setup.py`. O Output Log mostra o que faltou nas linhas que começam com `Uptown:`.

## Controles

| Tecla | Controle | Ação |
|---|---|---|
| W A S D / setas | gatilhos e analógico | dirigir, frear, dar ré |
| Espaço | B / círculo | freio de mão |
| C | Y / triângulo | câmera: atrás, de lado, no capô |
| R | View | recomeçar (custa US$ 500) |
| P | | piloto automático |

## O que foi testado e o que não foi

| Parte | Situação |
|---|---|
| Física, entregas, ponte, salto com a casa | testadas fora da Unreal com `Tests/run.sh` |
| Modelos e cenário | vistos em renders do Blender (`Art/previews`), com o cenário e as posições que a física calcula |
| C++ da Unreal | só checagem de sintaxe com cabeçalhos simulados. **Nunca compilado na UE 5.6** |
| Script de montagem, materiais, luz e desempenho na Unreal | **nunca executados** |

As imagens em `Art/previews` são do **Blender**, não da Unreal.

## Assets grátis da Fab

A Fab exige login da Epic, por isso nada dela vem no projeto. Para usar um asset seu:

1. Na Fab, filtre por preço grátis, confira a licença e adicione ao projeto. Buscas úteis: `oak tree`, `wild grass`, `farm props`, `cow`.
2. Crie `Content/Python/uptown_fab.json` apontando para ele:

```json
{ "meshes": { "TreeA": "/Game/SeuPacote/SM_Oak" } }
```

3. Rode `uptown_setup.py` outra vez. Os nomes aceitos são os de `Art/fbx` sem o `SM_`. O asset novo precisa ter tamanho e ponto de origem parecidos com os do original.

## Pastas

- `Source/UptownHaul/UptownSim.h`: toda a física e as regras, sem nada da Unreal
- `Source/UptownHaul/UptownScenery.h`: gera terreno, estrada, viadutos, ponte e posições
- `Source/UptownHaul/UptownWorld.*`: mostra isso na Unreal (luz, câmera, som, controles)
- `Art/blender/build_assets.py`: cria os 22 modelos e exporta para `Art/fbx`
- `Art/blender/preview.py`: renderiza cenas do jogo sem a Unreal
- `Art/textures`: superfícies da Poly Haven (CC0). `Art/sounds`: sons feitos por fórmula
