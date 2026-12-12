# RSANS docs

The RSANS documentation site, built with [Astro](https://astro.build) and [Starlight](https://starlight.astro.build).

```sh
npm install
npm run dev       # serve at localhost:4321, reloading on changes
npm run build     # build the static site into dist/
npm run preview   # serve the built site
```

Pages are Markdown files in `src/content/docs/`, each one a route named after its path. The sidebar is set in `astro.config.mjs`.
