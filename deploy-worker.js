/*
 * Worker for the published build.
 *
 * /api/state keeps one copy of the C program's .dat files in D1, so every
 * visitor works on the same library.  Everything else is a plain asset
 * lookup for the hash-routed single page.
 *
 * The C core still owns every business rule; this file only moves the
 * files the C program wrote to and from storage.
 */

const STATE_PATH = '/api/state';
const MAX_BODY_BYTES = 5 * 1024 * 1024;   /* the six .dat files are a few KB */

export default {
  async fetch(request, env) {
    const url = new URL(request.url);
    if (url.pathname === STATE_PATH) return handleState(request, env);
    return env.ASSETS.fetch(request);
  }
};

function json(body, status = 200) {
  return new Response(JSON.stringify(body), {
    status,
    headers: {
      'content-type': 'application/json; charset=utf-8',
      'cache-control': 'no-store'
    }
  });
}

/* Created once per isolate, so a fresh database needs no manual migration. */
let schemaReady = false;
async function ensureSchema(env) {
  if (schemaReady) return;
  await env.DB.prepare(
    'CREATE TABLE IF NOT EXISTS library_state (id INTEGER PRIMARY KEY CHECK (id = 1), version INTEGER NOT NULL, body TEXT NOT NULL, updated_at TEXT NOT NULL)'
  ).run();
  schemaReady = true;
}

async function readState(env) {
  await ensureSchema(env);
  const row = await env.DB.prepare('SELECT version, body FROM library_state WHERE id = 1').first();
  if (!row) return { version: 0, files: {} };
  try {
    return { version: row.version, files: JSON.parse(row.body) };
  } catch (err) {
    return { version: 0, files: {} };
  }
}

/* Writes are accepted only from this site's own pages: a cross-site form
 * or fetch must not be able to replace the library. */
function sameOrigin(request) {
  const url = new URL(request.url);
  const origin = request.headers.get('origin');
  const referer = request.headers.get('referer');
  let source = origin;
  if (!source && referer) {
    try { source = new URL(referer).origin; } catch (err) { return false; }
  }
  if (!source) return true;          /* same-origin fetch may omit Origin */
  try {
    return new URL(source).host === url.host;
  } catch (err) {
    return false;
  }
}

async function handleState(request, env) {
  if (!env.DB) return json({ error: 'Shared storage is not configured' }, 503);
  if (request.method === 'GET') {
    return json(await readState(env));
  }
  if (request.method !== 'PUT') {
    return json({ error: 'Method not allowed' }, 405);
  }
  if (!sameOrigin(request)) {
    return json({ error: 'Cross-origin writes are not allowed' }, 403);
  }
  const type = request.headers.get('content-type') || '';
  if (!type.toLowerCase().startsWith('application/json')) {
    return json({ error: 'Expected a JSON body' }, 415);
  }
  const declared = Number(request.headers.get('content-length') || 0);
  if (declared > MAX_BODY_BYTES) {
    return json({ error: 'The library data is too large' }, 413);
  }

  let text;
  let payload;
  try {
    text = await request.text();
    if (text.length > MAX_BODY_BYTES) {
      return json({ error: 'The library data is too large' }, 413);
    }
    payload = JSON.parse(text);
  } catch (err) {
    return json({ error: 'Invalid JSON body' }, 400);
  }
  if (!payload || typeof payload.files !== 'object' || payload.files === null) {
    return json({ error: 'Missing files' }, 400);
  }
  const names = Object.keys(payload.files);
  if (names.length > 6 ||
      names.some((n) => !/^(students|faculty|books|issues|transactions|settings)\.dat$/.test(n)) ||
      names.some((n) => typeof payload.files[n] !== 'string')) {
    return json({ error: 'Unexpected files in the payload' }, 400);
  }

  const baseVersion = Number(payload.version) || 0;
  const body = JSON.stringify(payload.files);
  const updatedAt = new Date().toISOString();

  if (baseVersion === 0) {
    /* First write creates the row.  Losing a race means someone else
       already seeded the library, which is reported back as a conflict. */
    const created = await env.DB.prepare(
      'INSERT OR IGNORE INTO library_state (id, version, body, updated_at) VALUES (1, 1, ?, ?)'
    )
      .bind(body, updatedAt)
      .run();
    if (created.meta && created.meta.changes) return json({ version: 1 });
    return json(await readState(env), 409);
  }

  /* Version check is part of the UPDATE, so a stale browser cannot
     silently overwrite a change made somewhere else. */
  const updated = await env.DB.prepare(
    'UPDATE library_state SET version = version + 1, body = ?, updated_at = ? WHERE id = 1 AND version = ?'
  )
    .bind(body, updatedAt, baseVersion)
    .run();

  if (updated.meta && updated.meta.changes) {
    return json({ version: baseVersion + 1 });
  }
  return json(await readState(env), 409);
}
