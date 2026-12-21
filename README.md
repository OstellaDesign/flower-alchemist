<a href="https://github.com/OstellaDesign/OstellaDesign/blob/main/gradus/alchymista.md"><img src="https://raw.githubusercontent.com/OstellaDesign/OstellaDesign/main/assets/gradus/alchymista.png" width="72" height="72" alt="ALCHYMISTA · The Alchemist" align="right"></a>

# FLOWER ALCHEMIST

Flower Alchemist grows a botanical illustration from a word. Its **20 procedural flower forms** have different petal arrangements, symmetries, and silhouettes, from fringed Dianthus and sunflower disks to irises with threefold symmetry. Grow one bloom or a branched cluster, adjust seeded variation and aging, then save the cultivar recipe or export the artwork as a PNG.

**[Download Flower Alchemist for Windows x64](https://github.com/OstellaDesign/flower-alchemist/releases/latest/download/flower.exe)** · [Release notes, source, and checksums](https://github.com/OstellaDesign/flower-alchemist/releases/latest)

[Watch Flower Alchemist in action](https://ostella.design/applications/flower/)

![Four red Nymphaea blooms grown from the word Eclipse with Cluster enabled and cultivar details expanded](docs/images/flower-alchemist-cluster.png)

*Turn on **Cluster** to grow four blooms from the same seed.*

## Run on Windows

Save `flower.exe` in a writable folder and open it. Press **1** on the launcher to enter the studio.

The executable is unsigned. To check your download, run `Get-FileHash .\flower.exe -Algorithm SHA256` in PowerShell from the download folder and compare the result with [SHA256SUMS.txt](https://github.com/OstellaDesign/flower-alchemist/releases/latest/download/SHA256SUMS.txt).

- Type a seed and press **Enter** or select **Synthesize bloom**. Choose **Normal** or **Turbo** to change the animation speed.
- Set **Anomalies** to change how much seed-driven variation the next synthesis adds. Enable **Cluster** to grow a branched group of the same cultivar.
- Move **Aging** to change the current bloom. Expand **Cultivar details** to inspect the generated parameters.
- Use **Save recipe** or **Ctrl+S** to record the displayed cultivar as JSON. Use **Open recipe**, **Ctrl+O**, or drop a recipe on the canvas to restore it. Use **Export PNG** or **Ctrl+E** to choose where to save a 3072 × 3072 image.

New recipes record the seed, aging, anomaly rate, layout, and pigment mode. Recipes from v0.1.0 still open as single blooms with uniform pigment.

The app renders locally. Portable settings and default export folders live beside the executable.

![The Eclipse cluster with curved stems and drooping blooms near the upper end of the Aging slider](docs/images/flower-alchemist-recipe.png)

*The same cluster after moving **Aging** toward Overwrought. The recipe keeps the seed and settings together.*

## The math behind the blooms

The text seed creates a repeatable cultivar recipe, which each flower generator interprets with its own geometry. The iris uses polar curves to alternate three broad outer lobes with three smaller inner lobes. In the sunflower and daisy-style disks, Vogel’s phyllotaxis model places successive points about 137.5° apart with radius proportional to the square root of the point index. That gives each point roughly the same area while producing the familiar spiral pattern. [Vogel’s sunflower paper](https://doi.org/10.1016/0025-5564(79)90080-4) · [Flower geometry source](sources/FERRUM/COMPLETE/flower/src/flower_builder.cpp)

A Gray–Scott reaction–diffusion grid maps the recipe’s colors across individual petal segments. The seed also drives repeatable geometric variations when anomalies are enabled. Aging reduces a modeled turgor value and applies greater droop toward petal tips. [Pearson’s reaction–diffusion study](https://doi.org/10.1126/science.261.5118.189) · [Pigment source](sources/FERRUM/COMPLETE/flower/src/flower_pigment.cpp) · [Aging source](sources/FERRUM/COMPLETE/flower/src/alchemist_studio.cpp)

## Build from source

See the [Windows build guide](build.md) for static Qt, the portable configuration, and the geometry tests.

## Gradus identity

**[ALCHYMISTA](https://github.com/OstellaDesign/OstellaDesign/blob/main/gradus/alchymista.md) · The Alchemist.** A word becomes a cultivar. The seed sets the ingredients, then geometry, pigment, and aging shape the bloom.

## About this project

I’m a graphic designer who builds software as a hobby with AI assistance. Try it on your own setup before relying on it for important work. Bug reports and constructive feedback are welcome.

Made by **OstellaDesign**. First-party code is available under [GPL-3.0-or-later](LICENSE). [Third-party notices](third_party/index.md)
