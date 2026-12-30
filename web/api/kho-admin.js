// Admin actions (password in the JSON body): list what is stored, delete a file or a whole folder, and keep the delete list.
const { list, del, put } = require('@vercel/blob');
const { passwordSet, okPassword, safeRel, PREFIX, DEL_PATH } = require('./_kho');

async function listAll(prefix) {
  const out = [];
  let cursor;
  do {
    const r = await list({ prefix, limit: 1000, cursor });
    out.push(...r.blobs);
    cursor = r.hasMore ? r.cursor : undefined;
  } while (cursor);
  return out;
}

async function readDel() {
  const meta = (await list({ prefix: DEL_PATH, limit: 1 })).blobs[0];
  if (!meta) return [];
  try {
    const j = await (await fetch(meta.url + '?t=' + Date.now())).json();
    return Array.isArray(j) ? j : [];
  } catch (e) { return []; }
}

module.exports = async (req, res) => {
  try {
    const b = typeof req.body === 'string' ? JSON.parse(req.body) : (req.body || {});
    if (!passwordSet()) return res.status(500).json({ error: 'Trên Vercel chưa đặt biến ADMIN_PASSWORD (Settings > Environment Variables), rồi Redeploy' });
    if (!okPassword(b.password)) return res.status(403).json({ error: 'Sai mật khẩu' });
    if (b.action === 'list') {
      const blobs = await listAll(PREFIX);
      let used = 0;
      const items = blobs.map((x) => { used += x.size; return { p: x.pathname.slice(PREFIX.length), s: x.size }; });
      return res.status(200).json({ items, used, limit: 1024 * 1024 * 1024 });
    }
    if (b.action === 'read') {   // text of a small .txt file in the store (word lists)
      const rel = String(b.path || '');
      if (!safeRel(rel) || !rel.endsWith('.txt')) return res.status(400).json({ error: 'Đường dẫn không hợp lệ' });
      const meta = (await list({ prefix: PREFIX + rel, limit: 5 })).blobs.find((x) => x.pathname === PREFIX + rel);
      if (!meta) return res.status(200).json({ text: '' });
      const r = await fetch(meta.url + '?t=' + Date.now());
      return res.status(200).json({ text: (await r.text()).slice(0, 20000) });
    }
    if (b.action === 'delete') {
      const target = String(b.path || '');
      if (!safeRel(target.replace(/\/$/, ''))) return res.status(400).json({ error: 'Đường dẫn không hợp lệ' });
      const clean = target.replace(/\/$/, '');
      const blobs = await listAll(PREFIX + clean);
      const mine = blobs.filter((x) => x.pathname === PREFIX + clean || x.pathname.startsWith(PREFIX + clean + '/'));
      if (mine.length) await del(mine.map((x) => x.url));
      const d = await readDel();
      if (!d.includes(clean)) d.push(clean);
      await put(DEL_PATH, JSON.stringify(d.slice(-300)), { access: 'public', addRandomSuffix: false, allowOverwrite: true, contentType: 'application/json', cacheControlMaxAge: 0 });
      return res.status(200).json({ ok: true, removed: mine.length });
    }
    res.status(400).json({ error: 'action?' });
  } catch (e) {
    const m = String(e.message || e);
    res.status(500).json({ error: /token/i.test(m) ? 'Trên Vercel chưa tạo kho lưu trữ Blob (Storage > Create > Blob, nối với dự án rồi Redeploy)' : m });
  }
};
