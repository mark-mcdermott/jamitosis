# Jamitosis

A lightweight standalone VST3 host for playing and practicing on macOS and Windows.

Pick a favorite like **Bass Station — P Funk Bass** and play. Add a plate reverb, adjust the mix and save a second favorite. Next time, either sound is one selection away.

**Planning stage.** There is no runnable build yet. The first release will focus on one instrument, a chain of effects and reliable recall. Recording, sequencing and a timeline are outside its scope.

- [Product specification](docs/product.md) covers playing, saving sounds and startup behavior.
- [Architecture](docs/architecture.md) describes the proposed design and compatibility risks.
- [Roadmap](docs/roadmap.md) defines release milestones and checks.

## Local configuration

No environment variables are currently required. If a setting is introduced, document its name and a safe placeholder in `.env-example`. Keep real values in an ignored local file or a credential store. Never commit credentials, signing material, personal sessions or third-party plug-in binaries.
