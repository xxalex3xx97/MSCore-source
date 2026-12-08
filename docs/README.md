# MSCore docs

The documentation site is built with [VitePress](https://vitepress.dev). The markdown pages in this folder are the source; `docs/.vitepress/` holds the config and theme.

## Edit and build

```text
cd docs
npm ci
npm run docs:dev        # live preview at http://localhost:5173/
npm run docs:build      # production build into .vitepress/dist (base /MSCore/)
npm run docs:preview    # serve the production build
```

- Pages are plain markdown with a `title` in the front matter. Use `::: warning` / `::: info` containers for callouts and relative links like `[Native C API](/mod-authors/native-api.md)`.
- A new page needs an entry in `.vitepress/sidebar.json`.
- `ISOLATION.md` and this README are not part of the site (`srcExclude`).
- The published site is the `xxalex3xx97/MSCore` repo: its `docs/` is a copy of this folder, built and deployed by GitHub Actions.
