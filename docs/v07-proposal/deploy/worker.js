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

function contentTypeFor(key, obj) {
  const meta = obj?.httpMetadata?.contentType;
  if (meta) return meta;
  const dot = key.lastIndexOf(".");
  if (dot !== -1) {
    const ext = key.slice(dot).toLowerCase();
    if (MIME_TYPES[ext]) return MIME_TYPES[ext];
  }
  return "application/octet-stream";
}

function buildCandidates(pathname) {
  const trimmed = pathname.replace(/^\/+/, "");
  if (trimmed === "" || trimmed.endsWith("/")) {
    return [`${trimmed}index.html`];
  }
  const lastSegment = trimmed.slice(trimmed.lastIndexOf("/") + 1);
  if (lastSegment.includes(".")) {
    return [trimmed];
  }
  return [trimmed, `${trimmed}.html`, `${trimmed}/index.html`];
}

function buildHeaders(key, obj) {
  const headers = new Headers();
  headers.set("Content-Type", contentTypeFor(key, obj));
  if (obj?.httpEtag) {
    headers.set("ETag", obj.httpEtag);
  }
  headers.set(
    "Cache-Control",
    key.startsWith("assets/")
      ? "public, max-age=31536000, immutable"
      : "public, max-age=300",
  );
  headers.set("X-Content-Type-Options", "nosniff");
  headers.set("X-Frame-Options", "DENY");
  headers.set("Referrer-Policy", "strict-origin-when-cross-origin");
  return headers;
}

export default {
  async fetch(request, env) {
    const method = request.method.toUpperCase();
    if (method !== "GET" && method !== "HEAD") {
      return new Response("Method Not Allowed", {
        status: 405,
        headers: { Allow: "GET, HEAD" },
      });
    }

    let pathname;
    try {
      pathname = decodeURIComponent(new URL(request.url).pathname);
    } catch {
      return new Response("Bad Request", { status: 400 });
    }

    if (pathname.split("/").includes("..")) {
      return new Response("Forbidden", { status: 403 });
    }

    const candidates = buildCandidates(pathname);
    let matchedKey = null;
    let obj = null;

    for (const candidate of candidates) {
      const hit =
        method === "HEAD"
          ? await env.SITE.head(candidate)
          : await env.SITE.get(candidate);
      if (hit) {
        matchedKey = candidate;
        obj = hit;
        break;
      }
    }

    if (!obj) {
      const notFound =
        method === "HEAD"
          ? await env.SITE.head("404.html")
          : await env.SITE.get("404.html");
      if (!notFound) {
        return new Response("Not Found", { status: 404 });
      }
      return new Response(method === "HEAD" ? null : notFound.body, {
        status: 404,
        headers: buildHeaders("404.html", notFound),
      });
    }

    const headers = buildHeaders(matchedKey, obj);
    const ifNoneMatch = request.headers.get("If-None-Match");
    if (ifNoneMatch && obj.httpEtag && ifNoneMatch === obj.httpEtag) {
      if (method !== "HEAD" && obj.body) {
        await obj.body.cancel();
      }
      return new Response(null, { status: 304, headers });
    }

    return new Response(method === "HEAD" ? null : obj.body, {
      status: 200,
      headers,
    });
  },
};
