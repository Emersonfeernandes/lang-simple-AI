# PersonagemRaylib — Personagem 3D Mixamo com Raylib (C#)

Conversão do projeto Python/Ursina para **C# com Raylib-cs**.

---

## 📂 Estrutura dos Arquivos

```
.
├── PersonagemRaylib.csproj   # Projeto .NET com referência ao Raylib-cs (NuGet)
├── Program.cs                # Ponto de entrada — equivalente ao exemplo_mixamo.py
├── PersonagemAnimado.cs      # Classe base — carrega modelo .glb e gerencia animações
├── Jogador.cs                # Classe jogador — controle em 3ª pessoa (WASD, pulo, câmera)
├── README.md                 # Este arquivo
└── assets/                   # ← Coloque aqui os arquivos .glb do Mixamo
    ├── Ch09_nonPBR.glb       # Modelo do personagem
    ├── idle.glb              # Animação idle
    └── walk.glb              # Animação walk
```

---

## 🎮 Controles

| Tecla            | Ação                            |
|------------------|---------------------------------|
| `W` `A` `S` `D` | Mover personagem                |
| `Q` / `E`       | Girar câmera (orbital)          |
| `←` / `→`       | Girar câmera (setas)            |
| `Left Shift`    | Correr (se animação `run` existir) |
| `Espaço`        | Pular (se animação `jump` existir) |
| `ESC`           | Sair                            |

---

## 🛠️ Pré-requisitos

1. **.NET SDK 8.0** (ou superior) — [download aqui](https://dotnet.microsoft.com/download)
2. **Arquivos `.glb` do Mixamo** na pasta `assets/`

> **Nota:** O pacote `Raylib-cs` é baixado automaticamente pelo NuGet ao compilar. Você **não** precisa instalar o Raylib manualmente.

---

## 🚀 Criar o Projeto do Zero (opcional)

Se você quiser criar o projeto do zero em vez de usar o `.csproj` já incluído:

```bash
# 1. Criar um projeto console .NET
dotnet new console -n PersonagemRaylib -o .

# 2. Instalar o pacote Raylib-cs via NuGet
dotnet add package Raylib-cs --version 6.1.1
```

> Após isso, substitua o `Program.cs` gerado pelo `Program.cs` deste projeto.

---

## ▶️ Como Compilar e Executar

```bash
# 1. Restaurar dependências (baixa o Raylib-cs via NuGet automaticamente)
dotnet restore

# 2. Compilar e executar
dotnet run
```

Ou, para compilar separadamente:

```bash
dotnet build
dotnet run --no-build
```

---

## 📌 Mapeamento Python → C#

| Python (Ursina/Panda3D)      | C# (Raylib-cs)               |
|------------------------------|-------------------------------|
| `personagem_animado.py`      | `PersonagemAnimado.cs`        |
| `jogador.py`                 | `Jogador.cs`                  |
| `exemplo_mixamo.py`          | `Program.cs`                  |
| `Entity`, `Actor`            | `Model`, `ModelAnimation`     |
| `held_keys['w']`             | `Raylib.IsKeyDown(KeyboardKey.W)` |
| `time.dt`                    | `Raylib.GetFrameTime()`       |
| `camera.parent = pivo`       | Câmera orbital calculada manualmente |
| `actor.loop('idle')`         | `Tocar("idle")` + `AtualizarAnimacao()` |

---

## ⚠️ Diferenças Importantes

- **Raylib não tem "parenting" de câmera** como Ursina/Panda3D. A câmera orbital é calculada manualmente em `Jogador.cs` usando trigonometria.
- **Animações:** Raylib carrega animações com `LoadModelAnimations`. Cada arquivo `.glb` pode conter múltiplos clips.
- **Sem shader automático:** Raylib usa iluminação básica. Para efeitos avançados, use shaders customizados.
- **Texturas:** Raylib carrega as texturas embutidas no `.glb` automaticamente.
