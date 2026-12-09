import { fileURLToPath } from "node:url";
import { defineConfig } from "vite";
import solid from "vite-plugin-solid";

// One classic script without imports: EspWebUI concatenates every file in
// web/js into user.js, which the page loads as a deferred <script>.
export default defineConfig({
  plugins: [solid()],
  build: {
    outDir: fileURLToPath(new URL("../js", import.meta.url)),
    emptyOutDir: false, // web/js holds the hand-written scripts as well
    copyPublicDir: false,
    target: "es2020",
    lib: {
      entry: fileURLToPath(new URL("src/main.jsx", import.meta.url)),
      formats: ["iife"],
      name: "jaroliftComponents",
      fileName: () => "solid_components.js",
    },
  },
});
