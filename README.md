# NebulaCore

Um shoot'em up vertical frenético com progressão roguelite, desenvolvido em C com SDL3.

Avance por 5 setores de organismos alienígenas, escolha upgrades de arma entre cada onda e monte uma nave completamente diferente a cada run. Cada setor termina com uma batalha de chefe. O chefe final, AION, combate em quatro fases brutais.

---

## Gameplay

Cada run é composta por 5 setores, cada um contendo 3 ondas de inimigos, um estágio-desafio e uma batalha de chefe. Após cada onda você escolhe 1 de 3 upgrades aleatórios. Após cada chefe você escolhe um módulo especial. Os upgrades se acumulam e interagem — uma run pode tomar direções completamente diferentes dependendo das escolhas feitas.

### Naves

| Nave | Descrição |
|------|-----------|
| CORE-9 Nomad | Base equilibrada. Funciona com qualquer build. |
| Aster Runner | Esquiva mais longa, recompensa maior de graze. Feita para o risco. |
| Bulwark RX | Vidas extras e escudo. Lenta, mas difícil de matar. |
| Mantis Rig | Começa com Feixe Trator. Ganha mais créditos por run. |
| Prism-7 | Começa com Laser Contínuo. Frágil. |
| Null-Spear PX | Canhão duplo e alto crítico desde o início. Sem rede de segurança. |

As naves são desbloqueadas ao derrotar chefes específicos e compradas com créditos ganhos entre as runs.

### Upgrades

15 upgrades padrão oferecidos entre as ondas, 4 módulos especiais oferecidos após os chefes:

`Canhão Duplo` · `Spread Triple` · `Laser Contínuo` · `Cadência+` · `Feixe Trator` · `Dano Crítico` · `Bomba de Plasma` · `Autobusca` · `Corrente Elétrica` · `Campo de Gelo` · `Espelho de Plasma` · `Núcleo Sobrecarregado` · `Lança Dupla` · `Minas de Dispersão` · `Lança Gélida`

Módulos especiais: `Núcleo Prisma` · `Motor de Singularidade` · `Auxílio de Fase` · `Malha Iônica`

### Chefes

| Chefe | Mecânica |
|-------|----------|
| Aurelia Prime | Divide-se em três ao atingir 50% de HP |
| Kharvax, a Espinha do Vórtex | Atrai a nave para o centro com gravidade |
| Matriarca Naeva | Invoca inimigos continuamente até morrer |
| Ilyon Coração de Prisma | Imune a dano pelas laterais |
| PX-77 Marechal da Extinção | Espelha o seu próprio padrão de tiro |
| AION, o Núcleo da Névoa | Chefe final — quatro fases, uma para cada setor |

### Mecânicas

- **Core Burst** — especial carregável que libera uma explosão circular de energia; carrega ao matar inimigos
- **Esquiva** — dash com breve invulnerabilidade e cooldown de 2s
- **Foco** — segure para desacelerar a nave e revelar a hitbox real para desvios precisos
- **Graze** — passe rente às balas na borda da hitbox para ganhar pontos e carregar o Burst mais rápido; multiplicador acumula até 4×
- **Escudo** — absorve um hit antes de perder uma vida; restaurado ao coletar núcleos de reparo verdes
- **Combo** — sequência de abates multiplica a pontuação; reinicia ao expirar
- **Vidas extras por pontuação** — vida extra a cada 20.000 pontos, depois a cada 40.000

### Dificuldades

| Dificuldade | Vidas | Observações |
|-------------|-------|-------------|
| Fácil | 5 | Inimigos com status reduzidos |
| Normal | 3 | Base |
| Frenético | 3 | Padrões mais rápidos, +40% de dano recebido |
| Abissal | 2 | Sem vida extra por chefe, 2× dano recebido |
| Lunático | 1 | Sem escudo, sem módulos especiais |

Cada dificuldade é desbloqueada ao completar a anterior.

### Progressão

Os créditos ganhos ao fim de cada run são gastos na Garagem da Frota em novas naves e upgrades permanentes de hangar: Capacitor de Burst, Blindagem de Hangar, Grade de Salvamento e Superacelerador de Rail. Pontuações, conquistas, naves e upgrades de hangar são salvos em `save/profile.save`.

---

## Controles

| Ação | Teclas |
|------|--------|
| Mover | `WASD` / Setas |
| Atirar | `Espaço` / `Z` |
| Esquivar | `Shift esquerdo` |
| Foco + mostrar hitbox | `C` / `Ctrl` |
| Core Burst | `X` |
| Pausar | `P` |
| Escolher upgrade | `1` / `2` / `3` |
| Idioma | `L` / `←` `→` no menu |
| Dificuldade | `↑` `↓` no menu |
| Sair | `Esc` |

---

## Compilação

**Dependências:** SDL3, SDL3_image

```bash
# Debian/Ubuntu
sudo apt install libsdl3-dev libsdl3-image-dev

# Compilar e executar
make
./run.sh

# Teste de fumaça sem janela
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/nebulacore --smoke-test
```

### Windows (compilação cruzada a partir do Linux)

```bash
chmod +x build-windows.sh
./build-windows.sh
# Saída: nebulacore-windows-x64.zip
```

Requer `mingw-w64`. Baixa automaticamente as libs SDL3 pré-compiladas para MinGW.

### AppImage para Linux

```bash
chmod +x build-appimage.sh
./build-appimage.sh
# Saída: NebulaCore-x86_64.AppImage
```

Empacota todas as dependências. Os saves ficam em `~/.local/share/nebulacore/save/`.
