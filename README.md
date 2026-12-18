# Flower Alchemist

Flower Alchemist grows a botanical illustration from a word. Its **20 procedural flower forms** have different petal arrangements, symmetries, and silhouettes, from fringed Dianthus and sunflower disks to irises with threefold symmetry. Watch one unfold, change how it ages, then save the cultivar recipe or export the artwork as a PNG.

![Flower Alchemist with a cyan Dianthus bloom beside the seed, synthesis, and aging controls](docs/images/flower-alchemist-studio.png)

*The starting Dianthus cultivar in the studio.*

## Use Flower Alchemist

Open `flower.exe` from a writable folder. Press **1** on the launcher to enter the studio.

- Type a seed and press **Enter** or select **Synthesize bloom**. Choose **Normal** or **Turbo** to change the animation speed.
- Move **Aging** to change the current bloom. Expand **Cultivar details** to inspect the generated parameters.
- Use **Save recipe** or **Ctrl+S** to record the displayed cultivar as JSON. Use **Export PNG** or **Ctrl+E** to choose where to save an image.

The app renders locally. Portable settings and default export folders live beside the executable.

![An aged purple iris in Turbo mode beside the Recipe Saved confirmation](docs/images/flower-alchemist-recipe.png)

*An aged iris with its cultivar recipe saved.*

## The math behind the blooms

The text seed creates a repeatable cultivar recipe, which each flower generator interprets with its own geometry. The iris uses polar curves to alternate three broad outer lobes with three smaller inner lobes. In the sunflower and daisy-style disks, Vogel’s phyllotaxis model places successive points about 137.5° apart with radius proportional to the square root of the point index. That gives each point roughly the same area while producing the familiar spiral pattern. [Vogel’s sunflower paper](https://doi.org/10.1016/0025-5564(79)90080-4) · [Flower geometry source](sources/FERRUM/COMPLETE/flower/src/flower_builder.cpp)

A Gray–Scott reaction–diffusion grid supplies tint samples for blending the recipe’s colors. Aging reduces a modeled turgor value and applies greater droop toward petal tips. The models shape the illustration’s pigment and silhouette. [Pearson’s reaction–diffusion study](https://doi.org/10.1126/science.261.5118.189) · [Aging source](sources/FERRUM/COMPLETE/flower/src/alchemist_studio.cpp)

## Build from source

See the [Windows build guide](build.md) for static Qt, the portable configuration, and the geometry tests.

## Gradus identity

**ALCHYMISTA · The Alchemist.** Flower Alchemist belongs here because it transforms a word into a cultivar. The seed sets the ingredients, then geometry, pigment, and aging shape the bloom. [Explore the Gradus identities](https://github.com/OstellaDesign#gradus-identities)

## About this project

I’m a graphic designer by trade, building software for fun in my spare time. I vibe-coded this hobby project with AI assistance. I’m learning as I go, and constructive feedback and bug reports are welcome.

Made by OstellaDesign. The first-party code uses [GPL-3.0-or-later](LICENSE). [Third-party notices](third_party/index.md)
