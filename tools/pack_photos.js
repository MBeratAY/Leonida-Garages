'use strict';
const fs = require('fs');
const path = require('path');
const { spawnSync } = require('child_process');

const [vicerpf, gameDir, gameExe, assetDir, ownXml, liveRpf, stageDir, looseOut, vodkaLoose, outPath] = process.argv.slice(2);
const out = [];

// Yardimci hash fonksiyonlari (CHKS dogrulamasi icin)
function joaat(buf, seed = 0) {
  let h = seed >>> 0;
  for (let i = 0; i < buf.length; i++) {
    h = (h + buf[i]) >>> 0;
    h = (h + ((h << 10) >>> 0)) >>> 0;
    h = (h ^ (h >>> 6)) >>> 0;
  }
  h = (h + ((h << 3) >>> 0)) >>> 0;
  h = (h ^ (h >>> 11)) >>> 0;
  h = (h + ((h << 15) >>> 0)) >>> 0;
  return h >>> 0;
}
function crc32(buf) {
  let c = 0xFFFFFFFF;
  for (let i = 0; i < buf.length; i++) {
    c ^= buf[i];
    for (let k = 0; k < 8; k++) c = (c >>> 1) ^ (0xEDB88320 & (-(c & 1)));
  }
  return (~c) >>> 0;
}

const photoNames = ['obg_photo_01', 'obg_photo_02', 'obg_photo_03', 'obg_photo_04'];
for (const nm of photoNames) {
  const p = path.join(assetDir, `${nm}.png`);
  if (!fs.existsSync(p)) throw new Error(`Eksik 512x512 PNG: ${p}`);
}

// 1. 4 foto name64 hash
const hRes = spawnSync(vicerpf, ['hash', 'name64', ...photoNames], { encoding: 'utf8', timeout: 10000 });
const hashes = ((hRes.stdout || '') + '').trim().split(/\r?\n/).map(s => s.trim()).filter(Boolean);
if (hashes.length !== 4) throw new Error('name64 hash alinamadi!');

// 2. Canli (yedekten veya canlidan) realestate_data.zmt oku ve Blok-2'ye 4 foto ekle
const catRes = spawnSync(vicerpf, ['--exe', gameExe, 'cat', `${liveRpf}/realestate_data.zmt`], { encoding: null, timeout: 15000, maxBuffer: 16 * 1024 * 1024 });
if (catRes.status !== 0 || !catRes.stdout || catRes.stdout.length < 0x200) {
  throw new Error('realestate_data.zmt okunamadi: ' + (catRes.stderr || '').toString('utf8'));
}
const orig = Buffer.from(catRes.stdout);

const chunks = [];
let pos = 0;
while (pos + 8 <= orig.length) {
  const tag = orig.subarray(pos, pos + 4).toString('ascii');
  const sz  = orig.readUInt32BE(pos + 4);
  if (!/^[A-Z0-9_]{4}$/.test(tag) || sz < 8 || pos + sz > orig.length) break;
  chunks.push({ tag, pos, sz });
  pos += sz;
}
const chks = chunks.find(c => c.tag === 'CHKS');

const psinSz = orig.readUInt32BE(4);
const blocks = [];
let hdrOff = 8;
while (hdrOff + 16 <= psinSz && orig.readUInt32LE(hdrOff + 8) === 0xaaaaaaaa && orig.readUInt32LE(hdrOff + 12) === 0xaaaaaaaa) {
  blocks.push({ idx: blocks.length + 1, hdrOff, type: orig.readUInt32LE(hdrOff), len: orig.readUInt32LE(hdrOff + 4) });
  hdrOff += 16;
}
const dataStart = hdrOff + 8;
const blk1 = blocks[0];
const blk2 = blocks[1];
const blk3 = blocks[2];
const blk2Start = dataStart + blk1.len;
const blk2End   = blk2Start + blk2.len;
const blk3Start = blk2End;

const blk3Buf   = orig.subarray(blk3Start, blk3Start + blk3.len);
const acPtrPat  = Buffer.from('0200800b000000000400040000000000', 'hex');
const acPtrRel  = blk3Buf.indexOf(acPtrPat);
if (acPtrRel < 0) throw new Error('Atlantic Court _0xD3B1C6B1 bulunamadi!');
const acKeyRel  = blk3Buf.lastIndexOf(Buffer.from('11dfd2b1', 'hex'), acPtrRel);
const delta     = acPtrRel - acKeyRel;
const obgKeyRel = blk3Buf.indexOf(Buffer.from('12dfd2b1', 'hex'));
if (obgKeyRel < 0) throw new Error('0xB1D2DF12 bulunamadi!');
const obgPtrAbs = blk3Start + obgKeyRel + delta;

// Zaten 4 foto eklenmisse ustune cift ekleme yapma; sadece hashleri guncelle
let patched;
const curPtrHex = orig.subarray(obgPtrAbs, obgPtrAbs + 16).toString('hex');
if (curPtrHex === '00000000000000000000000000000000') {
  const addBytes = Buffer.alloc(32);
  for (let i = 0; i < 4; i++) addBytes.writeBigUInt64LE(BigInt(hashes[i]), i * 8);

  const work = Buffer.from(orig);
  const newPtr32 = (((blk2.len << 20) >>> 0) | 2) >>> 0;
  work.writeUInt32LE(newPtr32, obgPtrAbs);
  work.writeUInt32LE(0, obgPtrAbs + 4);
  work.writeUInt16LE(4, obgPtrAbs + 8);
  work.writeUInt16LE(4, obgPtrAbs + 10);
  work.writeUInt32LE(0, obgPtrAbs + 12);
  work.writeUInt32LE(blk2.len + 32, blk2.hdrOff + 4);
  work.writeUInt32BE(psinSz + 32, 4);

  patched = Buffer.concat([work.subarray(0, blk2End), addBytes, work.subarray(blk2End)]);
  out.push(`=== 1. realestate_data.zmt YAMALANDI (${orig.length} -> ${patched.length} B) ===`);
} else {
  const curPtr = orig.readUInt32LE(obgPtrAbs);
  const curOff = curPtr >>> 20;
  patched = Buffer.from(orig);
  for (let i = 0; i < 4; i++) patched.writeBigUInt64LE(BigInt(hashes[i]), blk2Start + curOff + i * 8);
  out.push(`=== 1. realestate_data.zmt MEVCUT 4 SLOT GUNCELLENDI (off=0x${curOff.toString(16)}) ===`);
}

// CHKS boyut ve saglama kontrolu
if (chks) {
  const origChkBE = orig.readUInt32BE(chks.pos + 12);
  const origChkLE = orig.readUInt32LE(chks.pos + 12);
  const preOrig   = orig.subarray(0, chks.pos);
  const newChksPos = patched.length - chks.sz;
  const preNew     = patched.subarray(0, newChksPos);

  patched.writeUInt32BE(patched.length, newChksPos + 8);

  const algos = [
    ['joaat(pre, 0)',          b => joaat(b, 0)],
    ['joaat(pre, 0x3FAC7125)', b => joaat(b, 0x3FAC7125)],
    ['crc32(pre)',             b => crc32(b)],
  ];
  let matchedAlgo = null;
  for (const [nm, fn] of algos) {
    const v = fn(preOrig);
    if (v === origChkBE) { matchedAlgo = { nm, fn, endian: 'BE' }; break; }
    if (v === origChkLE) { matchedAlgo = { nm, fn, endian: 'LE' }; break; }
  }
  if (matchedAlgo) {
    const nv = matchedAlgo.fn(preNew);
    if (matchedAlgo.endian === 'BE') patched.writeUInt32BE(nv, newChksPos + 12);
    else patched.writeUInt32LE(nv, newChksPos + 12);
    out.push(`  CHKS guncellendi: size=${patched.length} | ${matchedAlgo.nm} (${matchedAlgo.endian}) = 0x${nv.toString(16).padStart(8,'0')}`);
  } else {
    out.push(`  CHKS size guncellendi (${patched.length}); hash algoritmasi ozel (0x${origChkBE.toString(16)} korundu)`);
  }
}

// 3. Stage klasorunu kur (4d8357e43697c761.zmt.xml + patched realestate_data.zmt + 4 PNG)
fs.rmSync(stageDir, { recursive: true, force: true });
fs.rmSync(looseOut, { recursive: true, force: true });

const stageScrDir = path.join(stageDir, 'pack', 'story000', 'story000.rpf', 'levels', 'americas', 'script_data.rpf');
const stageTtpf   = path.join(stageDir, 'data', 'ttdb', 'ui', 'ttdb_ui.ttpf');
fs.mkdirSync(stageScrDir, { recursive: true });
fs.mkdirSync(stageTtpf, { recursive: true });

fs.copyFileSync(ownXml, path.join(stageScrDir, '4d8357e43697c761.zmt.xml'));
fs.writeFileSync(path.join(stageScrDir, 'realestate_data.zmt'), patched);
for (const nm of photoNames) {
  fs.copyFileSync(path.join(assetDir, `${nm}.png`), path.join(stageTtpf, `${nm}.png`));
}

// 4. vicerpf mod check
console.log('[1/3] vicerpf mod check calistiriliyor...');
const rChk = spawnSync(vicerpf, ['--exe', gameExe, 'mod', 'check', '--layer', 'vodka', gameDir, stageDir], { encoding: 'utf8', timeout: 60000 });
out.push('\n=== 2. vicerpf mod check ===');
out.push(`  exit=${rChk.status}`);
out.push(((rChk.stdout || '') + (rChk.stderr || '')).trim());
if (rChk.status !== 0) {
  fs.writeFileSync(outPath, out.join('\n') + '\n', 'utf8');
  throw new Error('mod check basarisiz!');
}

// 5. vicerpf mod pack --loose --layer vodka
console.log('[2/3] vicerpf mod pack --loose calistiriliyor (~806 MB ttdb_ui.ttpf + script_data.rpf)...');
const rPack = spawnSync(vicerpf, ['--exe', gameExe, 'mod', 'pack', '--loose', '--layer', 'vodka', '--out', looseOut, gameDir, stageDir], { encoding: 'utf8', timeout: 180000, maxBuffer: 16 * 1024 * 1024 });
out.push('\n=== 3. vicerpf mod pack --loose ===');
out.push(`  exit=${rPack.status}`);
out.push(((rPack.stdout || '') + (rPack.stderr || '')).trim());
if (rPack.status !== 0) {
  fs.writeFileSync(outPath, out.join('\n') + '\n', 'utf8');
  throw new Error('mod pack basarisiz!');
}

const packedRpf  = path.join(looseOut, 'story000', 'levels', 'americas', 'script_data.rpf');
const packedTtpf = path.join(looseOut, 'g', 'data', 'ttdb', 'ui', 'ttdb_ui.ttpf');
if (!fs.existsSync(packedRpf))  throw new Error('Paketlenen script_data.rpf bulunamadi!');
if (!fs.existsSync(packedTtpf)) throw new Error('Paketlenen ttdb_ui.ttpf bulunamadi!');

// 6. Paket dogrulama: 4 foto chunk kontrolu + script_data.rpf XML geri okuma
console.log('[3/3] Paketlenen ttdb_ui.ttpf ve script_data.rpf dogrulaniyor...');
out.push('\n=== 4. PAKET DOGRULAMA ===');
out.push(`  script_data.rpf: ${fs.statSync(packedRpf).size} B`);
out.push(`  ttdb_ui.ttpf:    ${(fs.statSync(packedTtpf).size / (1024 * 1024)).toFixed(2)} MB`);

for (let i = 0; i < 4; i++) {
  const keyHex = hashes[i].replace(/^0x/i, '').toLowerCase();
  const rC = spawnSync(vicerpf, ['--exe', gameExe, 'texture', 'chunks', packedTtpf, keyHex], { encoding: 'utf8', timeout: 15000 });
  if (rC.status !== 0) throw new Error(`Paketlenen ttdb_ui.ttpf icinde ${photoNames[i]} (${keyHex}) dogrulanamadi!`);
  out.push(`  [OK] ${photoNames[i]} (${keyHex}): ` + (rC.stdout || '').trim().replace(/\r?\n/g, ' | '));
}

const verConv = path.join(path.dirname(outPath), 're_adim172_verify_xml');
fs.rmSync(verConv, { recursive: true, force: true });
spawnSync(vicerpf, ['--exe', gameExe, 'convert', '--overwrite', '-o', verConv, `${packedRpf}/realestate_data.zmt`], { encoding: 'utf8', timeout: 15000 });
spawnSync(vicerpf, ['--exe', gameExe, 'convert', '--overwrite', '-o', verConv, `${packedRpf}/4d8357e43697c761.zmt`], { encoding: 'utf8', timeout: 15000 });

const walkXml = (d, acc = []) => {
  if (!fs.existsSync(d)) return acc;
  for (const e of fs.readdirSync(d, { withFileTypes: true })) {
    const p = path.join(d, e.name);
    if (e.isDirectory()) walkXml(p, acc);
    else if (e.name.endsWith('.xml')) acc.push(p);
  }
  return acc;
};
for (const xf of walkXml(verConv)) {
  const txt = fs.readFileSync(xf, 'utf8');
  const hasObg = txt.includes('0xB1D2DF12');
  const hasPtr = txt.includes('0200800f000000000400040000000000');
  out.push(`  [XML OK] ${path.basename(xf)} | 0xB1D2DF12=${hasObg}${xf.includes('realestate') ? ` | 4_foto_ptr=${hasPtr}` : ''}`);
  if (!hasObg) throw new Error(`${path.basename(xf)} icinde 0xB1D2DF12 kayip!`);
  if (xf.includes('realestate') && !hasPtr) throw new Error('realestate_data.zmt icinde 4 foto isaretcisi kayip!');
}

// 7. Canli VODKA loose mod klasorune yerlestir + gecici 806MB kopyayi temizle
const liveTtpfDest = path.join(vodkaLoose, 'g', 'data', 'ttdb', 'ui', 'ttdb_ui.ttpf');
fs.mkdirSync(path.dirname(liveTtpfDest), { recursive: true });
fs.copyFileSync(packedRpf, liveRpf);
fs.copyFileSync(packedTtpf, liveTtpfDest);
fs.rmSync(looseOut, { recursive: true, force: true });

out.push('\n=== 5. CANLI MODA KOPYALANDI ===');
out.push(`  -> ${liveRpf}`);
out.push(`  -> ${liveTtpfDest}`);
out.push('  (Gecici loose_out temizlendi)');

fs.writeFileSync(outPath, out.join('\n') + '\n', 'utf8');
