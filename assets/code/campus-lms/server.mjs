import { createServer } from "node:http";
import { readFile, stat } from "node:fs/promises";
import { extname, join, normalize, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const ROOT = fileURLToPath(new URL(".", import.meta.url));
const PORT = Number(process.env.PORT || 4173);
const HOST = process.env.HOST || "127.0.0.1";

const MIME = {
  ".html": "text/html; charset=utf-8",
  ".css": "text/css; charset=utf-8",
  ".js": "text/javascript; charset=utf-8",
  ".mjs": "text/javascript; charset=utf-8",
  ".json": "application/json; charset=utf-8",
  ".svg": "image/svg+xml",
  ".png": "image/png",
  ".jpg": "image/jpeg",
  ".jpeg": "image/jpeg",
  ".webp": "image/webp",
  ".ico": "image/x-icon",
};

function send(res, status, body, type = "text/plain; charset=utf-8") {
  res.writeHead(status, {
    "Content-Type": type,
    "Cache-Control": "no-store",
    "X-Content-Type-Options": "nosniff",
  });
  res.end(body);
}

const server = createServer(async (req, res) => {
  try {
    const url = new URL(req.url || "/", `http://${req.headers.host || HOST}`);
    const decodedPath = decodeURIComponent(url.pathname);
    const requested = decodedPath === "/" ? "index.html" : decodedPath.replace(/^\/+/, "");
    const safePath = normalize(requested);
    const fullPath = resolve(join(ROOT, safePath));

    if (!fullPath.startsWith(resolve(ROOT))) {
      send(res, 403, "Forbidden");
      return;
    }

    let filePath = fullPath;
    try {
      const info = await stat(filePath);
      if (info.isDirectory()) filePath = join(filePath, "index.html");
    } catch {
      filePath = join(ROOT, "index.html");
    }

    const content = await readFile(filePath);
    send(res, 200, content, MIME[extname(filePath).toLowerCase()] || "application/octet-stream");
  } catch (error) {
    console.error(error);
    send(res, 500, "Internal Server Error");
  }
});

server.listen(PORT, HOST, () => {
  console.log(`校园课业通已启动: http://${HOST}:${PORT}`);
});
