# Building the CyNCC manual

Use Node.js 22 or later and a built checkout of [CyDoc](https://github.com/MrMybal/CyDoc) **0.2.0**. In the CyDoc checkout, run `npm ci` and `npm run build`. The C++ library and the exported reader work without Node.js.

With CyDoc and CyNCC checked out side by side, run these commands from the CyNCC root.

```sh
node .CyDocBuild/generate.mjs build ../CyDoc
node .CyDocBuild/generate.mjs check ../CyDoc
```

Both commands validate the manual and write `Documentation/`. The final argument can point to another built CyDoc directory. Keep the tooling and private notes outside the export.

Edit `manual/en/` first. Increment `revision` for content changes and update the corresponding French file and `sourceRevision` together. Keep page, heading and media IDs identical. The PNG files in `assets/` are lossless copies of the benchmark's P6 images. Keep the reader notices in `assets/licenses/` in sync with the generator.

Open `Documentation/Documentation.html` locally and check both languages. Distribute the whole `Documentation/` directory.
