import { readdir } from "node:fs/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const DIST_DIR = path.join(ROOT, "site", ".vitepress", "dist");
// Must match `bucket_name` in wrangler.jsonc, which the Worker serves from.
const BUCKET = "symusic-v07-site";
const CONCURRENCY = 6;

const MIME_TYPES = {
  ".html": "text/html; charset=utf-8",
  ".js": "application/javascript; charset=utf-8",
  ".mjs": "application/javascript; charset=utf-8",
  ".css": "text/css; charset=utf-8",
  ".json": "application/json; charset=utf-8",
  ".svg": "image/svg+xml",
  ".png": "image/png",
  ".jpg": "image/jpeg",
  ".jpeg": "image/jpeg",
  ".webp": "image/webp",
  ".ico": "image/x-icon",
  ".woff2": "font/woff2",
  ".woff": "font/woff",
  ".txt": "text/plain; charset=utf-8",
  ".xml": "application/xml; charset=utf-8",
};

async function collectFiles(dir, prefix = "") {
  const entries = await readdir(dir, { withFileTypes: true });
  const files = [];
  for (const entry of entries) {
    const fullPath = path.join(dir, entry.name);
    const key = prefix ? `${prefix}/${entry.name}` : entry.name;
    if (entry.isDirectory()) {
      files.push(...(await collectFiles(fullPath, key)));
    } else if (entry.isFile()) {
      files.push({ key, fullPath });
    }
  }
  return files;
}

function contentTypeFor(key) {
  const ext = path.extname(key).toLowerCase();
  return MIME_TYPES[ext] || "application/octet-stream";
}

async function runRr(args) {
  const proc = Bun.spawn(["rr", ...args], {
    stdout: "pipe",
    stderr: "pipe",
  });
  const [stdout, stderr, code] = await Promise.all([
    new Response(proc.stdout).text(),
    new Response(proc.stderr).text(),
    proc.exited,
  ]);
  if (code !== 0) {
    throw new Error(`rr ${args.join(" ")} failed (${code}): ${stderr || stdout}`);
  }
  return stdout;
}

async function uploadBatch(items) {
  let cursor = 0;
  let done = 0;
  const workers = Array.from(
    { length: Math.min(CONCURRENCY, items.length) },
    async () => {
      while (cursor < items.length) {
        const item = items[cursor++];
        const ct = contentTypeFor(item.key);
        await runRr([
          "r2",
          "object",
          "put",
          BUCKET,
          item.key,
          item.fullPath,
          "--content-type",
          ct,
        ]);
        done++;
        if (done % 15 === 0 || done === items.length) {
          console.log(`Uploaded ${done}/${items.length} objects to R2 (${BUCKET})`);
        }
      }
    },
  );
  await Promise.all(workers);
}

async function pruneStaleKeys(keepKeys) {
  const raw = await runRr(["r2", "object", "list", BUCKET, "--json"]);
  const parsed = JSON.parse(raw);
  const objects = Array.isArray(parsed)
    ? parsed
    : Array.isArray(parsed.objects)
      ? parsed.objects
      : [];
  // Hashed assets are never pruned: HTML cached for up to 300 s (worker.js)
  // can still reference the previous build's assets.
  const stale = objects
    .map((o) => (typeof o === "string" ? o : o.key || o.name))
    .filter((k) => k && !keepKeys.has(k) && !k.startsWith("assets/"));

  if (stale.length === 0) return;
  console.log(`Pruning ${stale.length} stale R2 objects...`);
  let cursor = 0;
  const workers = Array.from(
    { length: Math.min(CONCURRENCY, stale.length) },
    async () => {
      while (cursor < stale.length) {
        const key = stale[cursor++];
        await runRr(["r2", "object", "delete", BUCKET, key]);
      }
    },
  );
  await Promise.all(workers);
}

const allFiles = await collectFiles(DIST_DIR);
// Upload hashed assets first, then HTML/root files last to avoid 404 windows during cutover.
const assets = allFiles.filter((f) => f.key.startsWith("assets/"));
const pages = allFiles.filter((f) => !f.key.startsWith("assets/"));

console.log(
  `Syncing ${allFiles.length} files (${assets.length} assets, ${pages.length} pages) -> R2 bucket "${BUCKET}"`,
);
await uploadBatch(assets);
await uploadBatch(pages);
await pruneStaleKeys(new Set(allFiles.map((f) => f.key)));
console.log("R2 sync complete.");
