'use strict';

/**
 * Leonida Garages — Multi-Garage Build Engine
 *
 * Reads config/garages.json and clean vanilla vicerpf 0.16 XMLs, then:
 *   1. Validates all enabled garages (1..10 slots, spacing warnings, sorted key gaps, zero collisions)
 *   2. Auto-allocates deterministic, collision-free hashes for any new garage without pinned hashes
 *   3. Patches all 7 story000 XMLs for ALL enabled garages in a single pass
 *   4. Generates src/garages_generated.hpp (C++20 constexpr table for plugin.cpp)
 *   5. Generates out/scripts/leonida_garages.luau (from templates/leonida_garages.template.luau)
 *   6. Optionally runs `vicerpf mod check` and `vicerpf mod pack --loose --layer vodka` (--pack)
 *
 * Usage:
 *   node tools/build_leonida_garages.js [--config path] [--out dir] [--pack] [--lock-hashes] [--game dir]
 */

const fs = require('fs');
const path = require('path');
const { execFileSync } = require('child_process');

// ---------------------------------------------------------------------------
// CLI Arguments
// ---------------------------------------------------------------------------
const ROOT = path.resolve(__dirname, '..');
const args = process.argv.slice(2);
function getFlag(name, fallback) {
  const i = args.indexOf(name);
  if (i >= 0 && i + 1 < args.length) return args[i + 1];
  return fallback;
}
const hasFlag = name => args.includes(name);

const CONFIG_PATH   = path.resolve(getFlag('--config', path.join(ROOT, 'config', 'garages.json')));
const CLEAN_ROOT    = process.env.LEONIDA_CLEAN_ROOT ? path.resolve(process.env.LEONIDA_CLEAN_ROOT) : (path.resolve(getFlag('--clean',  'C:\\GTA6_GarajMod\\test_28_5slot\\clean')));
const VICERPF_EXE   = path.resolve(getFlag('--vicerpf','C:\\GTA6_GarajMod\\tools\\vicerpf_016\\vicerpf.exe'));
const OUT_ROOT      = path.resolve(getFlag('--out',    path.join(ROOT, 'out')));
const CPP_GEN_PATH  = path.resolve(getFlag('--cpp-out',path.join(ROOT, 'src', 'garages_generated.hpp')));
const LUAU_TMPL     = path.resolve(getFlag('--luau-tmpl', path.join(ROOT, 'templates', 'leonida_garages.template.luau')));
const DO_PACK       = hasFlag('--pack');
const LOCK_HASHES   = hasFlag('--lock-hashes');

function detectGameDir() {
  const explicit = getFlag('--game', '');
  if (explicit) return path.resolve(explicit);
  try {
    const cfgPath = path.join(process.env.APPDATA || '', 'app.skuza.vodka', 'launcher-config.json');
    if (fs.existsSync(cfgPath)) {
      const cfg = JSON.parse(fs.readFileSync(cfgPath, 'utf8'));
      if (cfg && cfg.paths && cfg.paths.gameDir && fs.existsSync(cfg.paths.gameDir)) {
        return cfg.paths.gameDir;
      }
    }
  } catch (_) {}
  return 'C:\\Users\\BERAT\\Downloads\\GTA.6.Recomp-InsaneRamZes\\Game';
}
const GAME_DIR = detectGameDir();

// ---------------------------------------------------------------------------
// Engine Constants (GTA VI Build 1.0.2.1 — verified against live v1.0.2)
// ---------------------------------------------------------------------------
const ATL_PROP_U32   = 0x25797657;
const ATL_PROP_BE    = '0x25797657';
const ATL_TMPL_BE    = '0x1525E292';
const ATL_INNER_BE   = '0x204CFC5A';
const ATL_REA_U32    = 0xB1D2DF11;
const ATL_REA_BE     = '0xB1D2DF11';

const MULTI_PROP_U32 = 0x01C675FB;
const MULTI_PROP_BE  = '0x01C675FB';
const MULTI_IN1_U32  = 0x29A5F3A0;
const MULTI_IN1_BE   = '0x29A5F3A0';
const MULTI_IN2_U32  = 0x39A4CA32;
const MULTI_IN2_BE   = '0x39A4CA32';
const MULTI_REA_BE   = '0xE8E19F36';

const GARAGE01_BE    = '0xB614395B';
const GARAGE03_BE    = '0xFB904456';
const SLOT_INDOOR_BE = '0x8D67A626';

// Official vehicle slot hashes (indices 0..4 match v1.0.2 Ocean Beach save order!)
const OFFICIAL_SLOTS = [
  '0x2255FA35', // slotid_vehicle_0
  '0x1142580E', // slotid_vehicle_1
  '0xA772847C', // slotid_vehicle_2
  '0xCBE84D67', // slotid_vehicle_4 (v1.0.2 slot #4)
  '0xD6AA62EB', // slotid_vehicle_3 (v1.0.2 slot #5)
  '0xB687229D', // slotid_vehicle_5
  '0xA5B88100', // slotid_vehicle_6
  '0xDBFBED86', // slotid_vehicle_7
  '0xC9B648FB', // slotid_vehicle_8
  '0x80CDB72B', // slotid_vehicle_9
];

// Deterministic _0xDD48538C <kEY> hashes for expanding global garage_03 (0xFB904456) in catalog_price_sp
// Slots 0..2 already exist in vanilla garage_03; 3..4 match v1.0.2; 5..9 are clean unique keys
const EXTRA_SLOT_PRC_KEYS = {
  '0xD6AA62EB': '0x450A63D6',
  '0xCBE84D67': '0x8A670E33',
  '0xB687229D': '0x19BEF16A',
  '0xA5B88100': '0x33C7A112',
  '0xDBFBED86': '0x71E92C44',
  '0xC9B648FB': '0x2FEE2B8A',
  '0x80CDB72B': '0x82917D9E',
};

const MAX_SLOTS_PER_GARAGE = 10;

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
const indent  = l => l.length - l.trimStart().length;
const fmt     = v => (Math.round(v * 10000) / 10000).toString();
const fmtF    = v => { const s = fmt(v); return s.includes('.') ? `${s}f` : `${s}.0f`; };
const u32ToBe = v => '0x' + (v >>> 0).toString(16).toUpperCase().padStart(8, '0');
const parseHex = s => {
  if (typeof s === 'number') return s >>> 0;
  const m = /^0x([0-9a-fA-F]{1,8})$/.exec(String(s).trim());
  if (!m) throw new Error(`Gecersiz 32-bit hex hash: ${s}`);
  return parseInt(m[1], 16) >>> 0;
};
const addNewAttr = line => line.replace(/<Item(\s+[^>]*)?>/, (m, attrs) => `<Item${attrs || ''} new="1">`);
const dist3 = (a, b) => Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z);
const cEscape = s => String(s).replace(/\\/g, '\\\\').replace(/"/g, '\\"');
const luaEscape = s => String(s).replace(/\\/g, '\\\\').replace(/"/g, '\\"');

function findEnclosingItem(L, hitIdx, prefix) {
  let s = hitIdx;
  while (s >= 0 && !L[s].trim().startsWith(prefix)) s--;
  if (s < 0) throw new Error('Item baslangici bulunamadi: ' + prefix);
  const ind = indent(L[s]);
  let e = s + 1;
  while (e < L.length && !(L[e].trim() === '</Item>' && indent(L[e]) === ind)) e++;
  if (e >= L.length) throw new Error('Item bitisi bulunamadi: ' + prefix);
  return { s, e, ind };
}

function incParentN(L, itemStart, itemIndent, delta, optional) {
  for (let i = itemStart - 1; i >= 0; i--) {
    if (indent(L[i]) < itemIndent) {
      const m = /\bn="(\d+)"/.exec(L[i]);
      if (!m) { if (optional) return null; throw new Error('Ust kapsayicida n="" yok'); }
      const oldN = parseInt(m[1], 10);
      L[i] = L[i].replace(`n="${oldN}"`, `n="${oldN + delta}"`);
      return { oldN, newN: oldN + delta };
    }
  }
  if (optional) return null;
  throw new Error('Ust kapsayici bulunamadi');
}

function checkNextKeyBe(L, itemEnd, itemIndent, maxNewU32, label) {
  if (itemEnd + 1 < L.length && indent(L[itemEnd + 1]) === itemIndent && L[itemEnd + 1].trim().startsWith('<Item')) {
    for (let k = itemEnd + 2; k < Math.min(L.length, itemEnd + 6); k++) {
      const m = /<_0x6098A50E>(0x[0-9A-Fa-f]{8})<\/_0x6098A50E>/.exec(L[k]);
      if (m) {
        const nextU32 = parseInt(m[1], 16) >>> 0;
        if ((maxNewU32 >>> 0) >= nextU32) {
          throw new Error(`[${label}] Sira hatasi: ${u32ToBe(maxNewU32)} >= sonraki ${m[1]}`);
        }
        return;
      }
    }
  }
}

function extractPriceItem(raw, parentPos, itemType, keyBe) {
  const marker = `<_0x6098A50E>${keyBe}</_0x6098A50E>`;
  const hitPos = raw.indexOf(marker, parentPos);
  if (hitPos < 0) throw new Error(`catalog_price_sp: ${keyBe} bulunamadi`);
  const itemTag = `<Item type="${itemType}">`;
  const itemStart = raw.lastIndexOf(itemTag, hitPos);
  const lineStart = raw.lastIndexOf('\n', itemStart) + 1;
  const itemIndentStr = raw.slice(lineStart, itemStart);
  const closeMarker = '\n' + itemIndentStr + '</Item>';
  const closePos = raw.indexOf(closeMarker, hitPos);
  if (closePos < 0) throw new Error(`catalog_price_sp: ${keyBe} kapanis </Item> bulunamadi`);
  let itemEnd = closePos + closeMarker.length;
  if (raw[itemEnd] === '\r') itemEnd++;
  if (raw[itemEnd] === '\n') itemEnd++;
  return { lineStart, itemEnd, itemTag, text: raw.slice(lineStart, itemEnd) };
}

function insertPriceItemsBatch(raw, parentTag, itemType, anchorKeyBe, itemsSpec) {
  // itemsSpec: Array<{ shapeKeyBe, newKeyBe, newKeyU32, transform?: (str)=>str }> sorted ascending by newKeyU32
  const pRe = new RegExp(`<${parentTag} n="(\\d+)">`);
  const pm = pRe.exec(raw);
  if (!pm) throw new Error(`catalog_price_sp: ${parentTag} yok`);
  const oldN = parseInt(pm[1], 10);
  const parentPos = pm.index;

  const anchor = extractPriceItem(raw, parentPos, itemType, anchorKeyBe);
  const nm = /<_0x6098A50E>(0x[0-9A-Fa-f]{8})<\/_0x6098A50E>/.exec(raw.slice(anchor.itemEnd, anchor.itemEnd + 300));
  const maxNew = itemsSpec[itemsSpec.length - 1].newKeyU32 >>> 0;
  if (nm && maxNew >= (parseInt(nm[1], 16) >>> 0)) {
    throw new Error(`[PRICE:${parentTag}] Sira hatasi: ${u32ToBe(maxNew)} >= ${nm[1]}`);
  }

  const chunks = [];
  for (const spec of itemsSpec) {
    const shape = extractPriceItem(raw, parentPos, itemType, spec.shapeKeyBe);
    let cloneStr = shape.text.replaceAll(spec.shapeKeyBe, spec.newKeyBe);
    cloneStr = cloneStr.replace(shape.itemTag, `<Item type="${itemType}" new="1">`);
    if (spec.transform) cloneStr = spec.transform(cloneStr);
    chunks.push(cloneStr);
  }

  const beforeParent = raw.slice(0, parentPos);
  const mid = raw.slice(parentPos, anchor.itemEnd)
    .replace(`<${parentTag} n="${oldN}">`, `<${parentTag} n="${oldN + itemsSpec.length}">`);
  const tail = raw.slice(anchor.itemEnd);
  return beforeParent + mid + chunks.join('') + tail;
}

// ---------------------------------------------------------------------------
// Auto-derive geometry bounds if omitted in garages.json
// ---------------------------------------------------------------------------
function deriveGeometry(g) {
  let minX = Infinity, minY = Infinity, minZ = Infinity;
  let maxX = -Infinity, maxY = -Infinity, maxZ = -Infinity;
  for (const sl of g.slots) {
    minX = Math.min(minX, sl.x); maxX = Math.max(maxX, sl.x);
    minY = Math.min(minY, sl.y); maxY = Math.max(maxY, sl.y);
    minZ = Math.min(minZ, sl.z); maxZ = Math.max(maxZ, sl.z);
  }

  const avgZ = g.slots.reduce((s, sl) => s + sl.z, 0) / g.slots.length;
  const center = g.center || {
    x: Number(((minX + maxX) / 2).toFixed(4)),
    y: Number(((minY + maxY) / 2).toFixed(4)),
    z: Number((avgZ + 0.5).toFixed(4)),
  };

  let intMin, intMax;
  if (g.interior_aabb && g.interior_aabb.min && g.interior_aabb.max) {
    intMin = g.interior_aabb.min;
    intMax = g.interior_aabb.max;
  } else if (g.corners && g.corners.a && g.corners.b) {
    const a = g.corners.a, b = g.corners.b;
    intMin = [Math.min(a.x, b.x), Math.min(a.y, b.y), Math.min(a.z, b.z) - 2.0];
    intMax = [Math.max(a.x, b.x), Math.max(a.y, b.y), Math.max(a.z, b.z) + 3.5];
  } else {
    intMin = [minX - 5.5, minY - 5.5, minZ - 2.0];
    intMax = [maxX + 5.5, maxY + 5.5, maxZ + 3.5];
  }

  let npcBlock;
  if (g.npc_block && g.npc_block.center && g.npc_block.size && g.npc_block.min && g.npc_block.max) {
    npcBlock = g.npc_block;
  } else {
    const padXY = 3.0, padZ = 0.25;
    const nMin = [intMin[0] - padXY, intMin[1] - padXY, intMin[2] - padZ];
    const nMax = [intMax[0] + padXY, intMax[1] + padXY, intMax[2] + padZ];
    npcBlock = {
      center: [
        Number(((nMin[0] + nMax[0]) / 2).toFixed(2)),
        Number(((nMin[1] + nMax[1]) / 2).toFixed(2)),
        Number(((nMin[2] + nMax[2]) / 2).toFixed(2)),
      ],
      size: [
        Number(Math.max(12.0, nMax[0] - nMin[0]).toFixed(2)),
        Number(Math.max(12.0, nMax[1] - nMin[1]).toFixed(2)),
        Number(Math.max(5.0,  nMax[2] - nMin[2]).toFixed(2)),
      ],
      min: nMin.map(v => Number(v.toFixed(2))),
      max: nMax.map(v => Number(v.toFixed(2))),
    };
  }

  const spanXY = Math.hypot(intMax[0] - intMin[0], intMax[1] - intMin[1]) / 2;
  const zoneRadii = g.zone_radii || {
    extended: Math.max(110.0, Math.round(spanXY + 90.0)),
    property: Math.max(50.0,  Math.round(spanXY + 30.0)),
    interior: Math.max(32.0,  Math.round(spanXY + 12.0)),
    z_ref:    Number(avgZ.toFixed(2)),
    z_tol:    4.5,
  };

  return {
    center,
    interior_aabb: { min: intMin, max: intMax },
    npc_block: npcBlock,
    zone_radii: zoneRadii,
  };
}

// ---------------------------------------------------------------------------
// Load Config & Clean Vanilla XMLs
// ---------------------------------------------------------------------------
console.log('=== Leonida Garages Multi-Garage Build Engine ===');
console.log(`  Config  : ${CONFIG_PATH}`);
console.log(`  Clean   : ${CLEAN_ROOT}`);
console.log(`  Out     : ${OUT_ROOT}`);

const cfg = JSON.parse(fs.readFileSync(CONFIG_PATH, 'utf8').replace(/^\uFEFF/, ''));
if (!Array.isArray(cfg.garages) || cfg.garages.length === 0) {
  throw new Error('garages.json icinde en az 1 garaj olmali!');
}

const enabledRaw = cfg.garages.filter(g => g.enabled !== false);
if (enabledRaw.length === 0) throw new Error('Etkin (enabled=true) garaj yok!');
if (enabledRaw.length > 64) throw new Error('En fazla 64 garaj desteklenir!');

const cleanFiles = {
  cat: path.join(CLEAN_ROOT, 'cat', 'pack', 'story000', 'story000.rpf', 'data', 'itemdatabase', 'catalog_sp.rpf', 'catalog_sp.zmt.xml'),
  prc: path.join(CLEAN_ROOT, 'prc', 'pack', 'story000', 'story000.rpf', 'data', 'itemdatabase', 'catalog_price_sp.rpf', 'catalog_price_sp.zmt.xml'),
  unl: path.join(CLEAN_ROOT, 'unl', 'pack', 'story000', 'story000.rpf', 'data', 'itemdatabase', 'catalog_unlocks_sp.zmt.xml'),
  awd: path.join(CLEAN_ROOT, 'awd', 'pack', 'story000', 'story000.rpf', 'data', 'itemdatabase', 'catalog_awards_sp.rpf', 'catalog_awards_sp.zmt.xml'),
  rea: path.join(CLEAN_ROOT, 'rea', 'pack', 'story000', 'story000.rpf', 'levels', 'americas', 'script_data.rpf', 'realestate_data.zmt.xml'),
  own: path.join(CLEAN_ROOT, 'own', 'pack', 'story000', 'story000.rpf', 'levels', 'americas', 'script_data.rpf', '4d8357e43697c761.zmt.xml'),
  gm:  path.join(CLEAN_ROOT, 'gm',  'pack', 'story000', 'story000.rpf', 'levels', 'americas', 'systems_gamemode_data', 'systems_gamemode_story000_data.rpf', '87b4d574e51be485.zmt.xml'),
};
for (const [k, fp] of Object.entries(cleanFiles)) {
  if (!fs.existsSync(fp)) throw new Error(`Temiz vanilla XML bulunamadi (${k}): ${fp}`);
}

const catRaw = fs.readFileSync(cleanFiles.cat, 'utf8');
const prcRaw = fs.readFileSync(cleanFiles.prc, 'utf8');
const unlRaw = fs.readFileSync(cleanFiles.unl, 'utf8');
const awdRaw = fs.readFileSync(cleanFiles.awd, 'utf8');
const reaRaw = fs.readFileSync(cleanFiles.rea, 'utf8');
const ownRaw = fs.readFileSync(cleanFiles.own, 'utf8');
const gmRaw  = fs.readFileSync(cleanFiles.gm,  'utf8');

const allocatedSet = new Set();
const usedInVanilla = u => {
  const b = u32ToBe(u);
  return allocatedSet.has(u >>> 0) ||
         catRaw.includes(b) || prcRaw.includes(b) || unlRaw.includes(b) ||
         awdRaw.includes(b) || reaRaw.includes(b) || ownRaw.includes(b) || gmRaw.includes(b);
};
const allocNext = cursorObj => {
  let u = (cursorObj.val + 1) >>> 0;
  while (usedInVanilla(u)) u = (u + 1) >>> 0;
  cursorObj.val = u;
  allocatedSet.add(u);
  return u;
};

// Find donor OWN key in 4d8357e43697c761
const ownLinesInit = ownRaw.split(/(?<=\n)/);
const ownDonorHit = ownLinesInit.findIndex(l => l.trim() === `<_0xE0C9ED17>${ATL_PROP_BE}</_0xE0C9ED17>`);
if (ownDonorHit < 0) throw new Error('4d8357e43697c761 icinde Atlantic Court bulunamadi!');
const ownDonorItem = findEnclosingItem(ownLinesInit, ownDonorHit, '<Item type="_0x00000100">');
const DONOR_OWN_BE = /<_0x6098A50E>(0x[0-9A-Fa-f]{8})<\/_0x6098A50E>/.exec(ownLinesInit[ownDonorItem.s + 1])[1];
const DONOR_OWN_U32 = parseHex(DONOR_OWN_BE);

const cursors = {
  prop: { val: ATL_PROP_U32 },
  tmpl: { val: MULTI_PROP_U32 },
  in1:  { val: MULTI_IN1_U32 },
  in2:  { val: MULTI_IN2_U32 },
  rea:  { val: ATL_REA_U32 },
  own:  { val: DONOR_OWN_U32 },
};

// Validate + resolve hashes & geometry for every enabled garage
const seenIds = new Set();
const garages = [];
let maxSlots = 5;
let hashesMutated = false;

for (let idx = 0; idx < enabledRaw.length; idx++) {
  const g = enabledRaw[idx];
  if (!g.id || !/^[a-z0-9_]+$/.test(g.id)) {
    throw new Error(`Garaj #${idx}: gecerli snake_case 'id' gerekli (${g.id})`);
  }
  if (seenIds.has(g.id)) throw new Error(`Yinelenen garaj id: ${g.id}`);
  seenIds.add(g.id);

  if (!g.name || typeof g.name !== 'string') throw new Error(`Garaj '${g.id}': 'name' gerekli`);
  if (!Array.isArray(g.slots) || g.slots.length < 1 || g.slots.length > MAX_SLOTS_PER_GARAGE) {
    throw new Error(`Garaj '${g.id}': slot sayisi 1..${MAX_SLOTS_PER_GARAGE} araliginda olmali (bulunan: ${g.slots ? g.slots.length : 0})`);
  }

  // Warn if any two slots are closer than 2.8m
  for (let i = 0; i < g.slots.length; i++) {
    for (let j = i + 1; j < g.slots.length; j++) {
      const d = dist3(g.slots[i], g.slots[j]);
      if (d < 2.8) {
        console.warn(`  [UYARI] ${g.id}: Slot #${i + 1} ve Slot #${j + 1} arasi mesafe ${d.toFixed(2)}m (< 2.8m)!`);
      }
    }
  }

  maxSlots = Math.max(maxSlots, g.slots.length);

  const hIn = g.hashes || {};
  const resolveHash = (field, cursor) => {
    if (hIn[field]) {
      const u = parseHex(hIn[field]);
      if (u <= cursor.val) {
        throw new Error(`Garaj '${g.id}': hashes.${field} (${u32ToBe(u)}) onceki anahtardan buyuk olmali (> ${u32ToBe(cursor.val)})`);
      }
      if (usedInVanilla(u)) {
        throw new Error(`Garaj '${g.id}': hashes.${field} (${u32ToBe(u)}) vanilla veya baska garajla cakisiyor!`);
      }
      cursor.val = u;
      allocatedSet.add(u);
      return u;
    }
    hashesMutated = true;
    return allocNext(cursor);
  };

  const propU32 = resolveHash('prop', cursors.prop);
  const tmplU32 = resolveHash('tmpl', cursors.tmpl);
  const in1U32  = resolveHash('in1',  cursors.in1);
  const in2U32  = resolveHash('in2',  cursors.in2);
  const reaU32  = resolveHash('rea',  cursors.rea);
  const ownU32  = resolveHash('own',  cursors.own);

  const slotVolBase    = hIn.slot_vol_base    ? parseHex(hIn.slot_vol_base)    : ((0x28A00001 + idx * 0x10000) >>> 0);
  const slotHandleBase = hIn.slot_handle_base ? parseHex(hIn.slot_handle_base) : ((0x28B00001 + idx * 0x10000) >>> 0);
  if (!hIn.slot_vol_base || !hIn.slot_handle_base) hashesMutated = true;

  const price = (typeof g.price === 'number' && g.price >= 0) ? Math.round(g.price) : 50000;
  const geom  = deriveGeometry(g);

  const resolved = {
    index: idx,
    id: g.id,
    name: g.name,
    district: g.district || 'Leonida',
    price,
    hashes: {
      propU32, propBe: u32ToBe(propU32),
      tmplU32, tmplBe: u32ToBe(tmplU32),
      in1U32,  in1Be:  u32ToBe(in1U32),
      in2U32,  in2Be:  u32ToBe(in2U32),
      reaU32,  reaBe:  u32ToBe(reaU32),
      ownU32,  ownBe:  u32ToBe(ownU32),
      slotVolBase,    slotVolBaseBe:    u32ToBe(slotVolBase),
      slotHandleBase, slotHandleBaseBe: u32ToBe(slotHandleBase),
    },
    center: geom.center,
    interior_aabb: geom.interior_aabb,
    npc_block: geom.npc_block,
    zone_radii: geom.zone_radii,
    slots: g.slots.map(sl => ({
      x: Number(sl.x),
      y: Number(sl.y),
      z: Number(sl.z),
      heading_rad: Number(sl.heading_rad),
    })),
  };
  garages.push(resolved);

  if (LOCK_HASHES) {
    g.hashes = {
      prop: resolved.hashes.propBe,
      tmpl: resolved.hashes.tmplBe,
      in1:  resolved.hashes.in1Be,
      in2:  resolved.hashes.in2Be,
      rea:  resolved.hashes.reaBe,
      own:  resolved.hashes.ownBe,
      slot_vol_base: resolved.hashes.slotVolBaseBe,
      slot_handle_base: resolved.hashes.slotHandleBaseBe,
    };
  }

  console.log(`  [Garaj #${idx}] ${resolved.name} (${resolved.slots.length} slot, $${resolved.price}) | Prop=${resolved.hashes.propBe} Rea=${resolved.hashes.reaBe} Vol=${resolved.hashes.slotVolBaseBe}`);
}

if (LOCK_HASHES && hashesMutated) {
  fs.writeFileSync(CONFIG_PATH, JSON.stringify(cfg, null, 2) + '\n', 'utf8');
  console.log(`  [LOCK] Otomatik atanan hash'ler kaydedildi: ${CONFIG_PATH}`);
}

// ---------------------------------------------------------------------------
// Prepare staging XML output paths (vicerpf 0.16 mod pack layout)
// ---------------------------------------------------------------------------
const xmlStage = path.join(OUT_ROOT, 'xml_stage');
const outXml = {
  cat: path.join(xmlStage, 'pack', 'story000', 'story000.rpf', 'data', 'itemdatabase', 'catalog_sp.rpf', 'catalog_sp.zmt.xml'),
  prc: path.join(xmlStage, 'pack', 'story000', 'story000.rpf', 'data', 'itemdatabase', 'catalog_price_sp.rpf', 'catalog_price_sp.zmt.xml'),
  unl: path.join(xmlStage, 'pack', 'story000', 'story000.rpf', 'data', 'itemdatabase', 'catalog_unlocks_sp.zmt.xml'),
  awd: path.join(xmlStage, 'pack', 'story000', 'story000.rpf', 'data', 'itemdatabase', 'catalog_awards_sp.rpf', 'catalog_awards_sp.zmt.xml'),
  rea: path.join(xmlStage, 'pack', 'story000', 'story000.rpf', 'levels', 'americas', 'script_data.rpf', 'realestate_data.zmt.xml'),
  own: path.join(xmlStage, 'pack', 'story000', 'story000.rpf', 'levels', 'americas', 'script_data.rpf', '4d8357e43697c761.zmt.xml'),
  gm:  path.join(xmlStage, 'pack', 'story000', 'story000.rpf', 'levels', 'americas', 'systems_gamemode_data', 'systems_gamemode_story000_data.rpf', '87b4d574e51be485.zmt.xml'),
};
if (fs.existsSync(xmlStage)) fs.rmSync(xmlStage, { recursive: true, force: true });
for (const fp of Object.values(outXml)) fs.mkdirSync(path.dirname(fp), { recursive: true });

// ===========================================================================
// 1. CATALOG_SP
// ===========================================================================
{
  const cat = catRaw.split(/(?<=\n)/);

  // 1-Layout: Expand garage_03 layout (0x3DF16464) to maxSlots (sorted ascending by <kEY>)
  {
    const hit = cat.findIndex(l => l.trim() === '<kEY>0x3DF16464</kEY>');
    if (hit < 0) throw new Error('catalog_sp: 0x3DF16464 layout bulunamadi!');
    const arrStart = cat.findIndex((l, i) => i > hit && l.trim().startsWith('<_0xE1B6DAA6 '));
    const arrEnd   = cat.findIndex((l, i) => i > arrStart && l.trim() === '</_0xE1B6DAA6>');
    const nl = cat[arrStart].endsWith('\r\n') ? '\r\n' : '\n';
    const itemInd = ' '.repeat(indent(cat[arrStart]) + 2);
    const subInd  = ' '.repeat(indent(cat[arrStart]) + 4);

    const needed = OFFICIAL_SLOTS.slice(0, maxSlots)
      .slice()
      .sort((a, b) => parseHex(a) - parseHex(b));
    const existingSet = new Set(['0x1142580E', '0x2255FA35', '0xA772847C']);

    const newLines = [];
    for (const sh of needed) {
      const attr = existingSet.has(sh) ? '' : ' new="1"';
      newLines.push(
        `${itemInd}<Item type="_0x282707AA"${attr}>${nl}`,
        `${subInd}<kEY>${sh}</kEY>${nl}`,
        `${subInd}<_0xA0562F2C>1</_0xA0562F2C>${nl}`,
        `${subInd}<_0x79520B8F>-1</_0x79520B8F>${nl}`,
        `${itemInd}</Item>${nl}`
      );
    }
    cat[arrStart] = cat[arrStart].replace(/\bn="\d+"/, `n="${needed.length}"`);
    cat.splice(arrStart + 1, arrEnd - arrStart - 1, ...newLines);
    console.log(`  [1-Layout] 0x3DF16464 -> ${needed.length} slot (sorted)`);
  }

  // 1A: Template (_0x5B78DB8F) — clone 0x01C675FB for every garage
  {
    const hit = cat.findIndex((l, i) =>
      l.trim() === `<kEY>${MULTI_PROP_BE}</kEY>` && i > 0 && cat[i - 1].includes('_0x6B6CD5A2')
    );
    const { s, e, ind } = findEnclosingItem(cat, hit, '<Item type="_0x00000100">');
    checkNextKeyBe(cat, e, ind, garages[garages.length - 1].hashes.tmplU32, '1A');
    const base = cat.slice(s, e + 1);
    const inserted = [];
    for (const g of garages) {
      const clone = base.map(l =>
        l.replaceAll(MULTI_PROP_BE, g.hashes.tmplBe)
         .replaceAll(MULTI_IN1_BE,  g.hashes.in1Be)
         .replaceAll(MULTI_IN2_BE,  g.hashes.in2Be)
      );
      clone[0] = addNewAttr(clone[0]);
      inserted.push(...clone);
    }
    const c = incParentN(cat, s, ind, garages.length);
    cat.splice(e + 1, 0, ...inserted);
    console.log(`  [1A] Templates +${garages.length} | n: ${c.oldN} -> ${c.newN}`);
  }

  // 1B-in1 & 1B-in2: Inner garage containers for every garage
  for (const [label, donorBe, fieldBe, fieldU32] of [
    ['1B-in1', MULTI_IN1_BE, 'in1Be', 'in1U32'],
    ['1B-in2', MULTI_IN2_BE, 'in2Be', 'in2U32'],
  ]) {
    const hit = cat.findIndex((l, i) =>
      l.trim() === `<_0x6098A50E>${donorBe}</_0x6098A50E>` &&
      i > 0 && cat[i - 1].trim().startsWith('<Item type="_0x00000101">')
    );
    const { s, e, ind } = findEnclosingItem(cat, hit, '<Item type="_0x00000101">');
    checkNextKeyBe(cat, e, ind, garages[garages.length - 1].hashes[fieldU32], label);
    const base = cat.slice(s, e + 1);
    const inserted = [];
    for (const g of garages) {
      const clone = base.map(l => l.replaceAll(donorBe, g.hashes[fieldBe]));
      clone[0] = addNewAttr(clone[0]);
      inserted.push(...clone);
    }
    const c = incParentN(cat, s, ind, garages.length);
    cat.splice(e + 1, 0, ...inserted);
    console.log(`  [${label}] +${garages.length} | n: ${c.oldN} -> ${c.newN}`);
  }

  // 1B-prop: Property ItemDef for every garage
  {
    const hit = cat.findIndex((l, i) =>
      l.trim() === `<_0x6098A50E>${ATL_PROP_BE}</_0x6098A50E>` &&
      i > 0 && cat[i - 1].trim().startsWith('<Item type="_0x00000101">')
    );
    const { s, e, ind } = findEnclosingItem(cat, hit, '<Item type="_0x00000101">');
    checkNextKeyBe(cat, e, ind, garages[garages.length - 1].hashes.propU32, '1B-prop');
    const base = cat.slice(s, e + 1);
    const inserted = [];
    for (const g of garages) {
      const clone = base.map(l =>
        l.replaceAll(ATL_PROP_BE, g.hashes.propBe)
         .replaceAll(ATL_TMPL_BE, g.hashes.tmplBe)
      );
      clone[0] = addNewAttr(clone[0]);
      inserted.push(...clone);
    }
    const c = incParentN(cat, s, ind, garages.length);
    cat.splice(e + 1, 0, ...inserted);
    console.log(`  [1B-prop] Properties +${garages.length} | n: ${c.oldN} -> ${c.newN}`);
  }

  // 1C: Pathsets (_0x30EF6F16) — exact slot_count pathsets per garage (all under in2 -> garage_03)
  {
    const hit = cat.findIndex(l => l.trim() === `<_0xD3B360C4>${ATL_PROP_BE}</_0xD3B360C4>`);
    const { s, e, ind } = findEnclosingItem(cat, hit, '<Item type="_0x00000103">');
    const oldPsBe = /<_0x6098A50E>(0x[0-9A-Fa-f]{8})<\/_0x6098A50E>/.exec(cat[s + 1])[1];
    const baseBlock = cat.slice(s, e + 1);

    const totalPathsets = garages.reduce((sum, g) => sum + g.slots.length, 0);
    const psKeys = [];
    let curPs = (parseHex(oldPsBe) + 1) >>> 0;
    for (let k = 0; k < totalPathsets; k++) {
      while (usedInVanilla(curPs)) curPs = (curPs + 1) >>> 0;
      psKeys.push(curPs);
      allocatedSet.add(curPs);
      curPs = (curPs + 1) >>> 0;
    }
    checkNextKeyBe(cat, e, ind, psKeys[psKeys.length - 1], '1C-pathsets');

    const inserted = [];
    let psIdx = 0;
    for (const g of garages) {
      for (let k = 0; k < g.slots.length; k++) {
        const newPsBe = u32ToBe(psKeys[psIdx++]);
        const vehSlot = OFFICIAL_SLOTS[k];
        const clone = baseBlock.map(l =>
          l.replaceAll(oldPsBe, newPsBe)
           .replaceAll(ATL_PROP_BE, g.hashes.propBe)
           .replaceAll(ATL_INNER_BE, g.hashes.in2Be)
           .replaceAll(GARAGE01_BE, GARAGE03_BE)
           .replaceAll(OFFICIAL_SLOTS[0], vehSlot)
        );
        clone[0] = addNewAttr(clone[0]);
        inserted.push(...clone);
      }
    }
    const c = incParentN(cat, s, ind, totalPathsets);
    cat.splice(e + 1, 0, ...inserted);
    console.log(`  [1C] Pathsets +${totalPathsets} | n: ${c.oldN} -> ${c.newN}`);
  }

  // 1D: Offer (_0x00000106) — preserves Atlantic Court's exact 3 media hashes (0xB13BD395, 0x67E84761, 0x96E3DDFB)
  {
    const hit = cat.findIndex((l, i) =>
      l.trim() === `<_0x6098A50E>${ATL_PROP_BE}</_0x6098A50E>` &&
      i > 0 && cat[i - 1].trim().startsWith('<Item type="_0x00000106">')
    );
    const { s, e, ind } = findEnclosingItem(cat, hit, '<Item type="_0x00000106">');
    checkNextKeyBe(cat, e, ind, garages[garages.length - 1].hashes.propU32, '1D');
    const base = cat.slice(s, e + 1);
    const inserted = [];
    for (const g of garages) {
      const clone = base.map(l => l.replaceAll(ATL_PROP_BE, g.hashes.propBe));
      clone[0] = addNewAttr(clone[0]);
      inserted.push(...clone);
    }
    const c = incParentN(cat, s, ind, garages.length);
    cat.splice(e + 1, 0, ...inserted);
    console.log(`  [1D] Offers +${garages.length} | n: ${c.oldN} -> ${c.newN}`);
  }

  fs.writeFileSync(outXml.cat, cat.join(''), 'utf8');
}

// ===========================================================================
// 2. CATALOG_PRICE_SP
// ===========================================================================
{
  let outPrc = prcRaw;

  // 2-Global: Expand global garage_03 (0xFB904456) to maxSlots (sorted ascending by <kEY>)
  {
    const g3Pos = outPrc.indexOf(`<_0x6098A50E>${GARAGE03_BE}</_0x6098A50E>`);
    if (g3Pos < 0) throw new Error('catalog_price_sp: global 0xFB904456 yok!');
    const arrStart = outPrc.indexOf('<_0x55A6049B n="3">', g3Pos);
    const arrEnd   = outPrc.indexOf('</_0x55A6049B>', arrStart);
    if (arrStart < 0 || arrEnd < 0) throw new Error('catalog_price_sp: global 0xFB904456 _0x55A6049B n="3" yok!');

    const inner = outPrc.slice(arrStart + '<_0x55A6049B n="3">'.length, arrEnd);
    const nl = inner.includes('\r\n') ? '\r\n' : '\n';
    const existingItems = [];
    const itemRx = /([ \t]*<Item type="_0xDD48538C">[\s\S]*?<\/Item>)/g;
    let m;
    while ((m = itemRx.exec(inner)) !== null) {
      const kM = /<kEY>(0x[0-9A-Fa-f]{8})<\/kEY>/.exec(m[1]);
      const sM = /<_0xAC2F285C>(0x[0-9A-Fa-f]{8})<\/_0xAC2F285C>/.exec(m[1]);
      existingItems.push({ keyU32: parseHex(kM[1]), slotBe: sM[1], text: m[1] });
    }
    const existingSlots = new Set(existingItems.map(x => x.slotBe));
    const leadMatch = /^(\r?\n)([ \t]*)<Item/.exec(inner);
    const itemIndent = leadMatch ? leadMatch[2] : '              ';
    const tailMatch = /(\r?\n[ \t]*)$/.exec(inner);
    const tailStr = tailMatch ? tailMatch[1] : `${nl}            `;

    const allSlotEntries = [...existingItems];
    for (let k = 0; k < maxSlots; k++) {
      const slotBe = OFFICIAL_SLOTS[k];
      if (existingSlots.has(slotBe)) continue;
      const keyBe = EXTRA_SLOT_PRC_KEYS[slotBe];
      if (!keyBe) throw new Error(`catalog_price_sp: ${slotBe} icin EXTRA_SLOT_PRC_KEYS tanimli degil!`);
      const s1 = itemIndent + '  ';
      const s2 = itemIndent + '    ';
      const block =
        `${itemIndent}<Item type="_0xDD48538C" new="1">${nl}` +
        `${s1}<kEY>${keyBe}</kEY>${nl}` +
        `${s1}<_0xAC2F285C>${slotBe}</_0xAC2F285C>${nl}` +
        `${s1}<Default type="_0x2AABA003">${nl}` +
        `${s2}<kEY>0x00000000</kEY>${nl}` +
        `${s2}<_0x9EA8B8F4>1</_0x9EA8B8F4>${nl}` +
        `${s2}<_0xEACC67FD>false</_0xEACC67FD>${nl}` +
        `${s2}<_0xC53812FF n="0" />${nl}` +
        `${s1}</Default>${nl}` +
        `${itemIndent}</Item>`;
      allSlotEntries.push({ keyU32: parseHex(keyBe), slotBe, text: block });
    }
    allSlotEntries.sort((a, b) => a.keyU32 - b.keyU32);
    const rebuilt = `<_0x55A6049B n="${allSlotEntries.length}">${nl}` +
      allSlotEntries.map(x => x.text).join(nl) + tailStr + '</_0x55A6049B>';
    outPrc = outPrc.slice(0, arrStart) + rebuilt + outPrc.slice(arrEnd + '</_0x55A6049B>'.length);
    console.log(`  [2-Global] 0xFB904456 -> ${allSlotEntries.length} slot (sorted)`);
  }

  // 2A: _0x77378909 — in1, in2, prop
  outPrc = insertPriceItemsBatch(outPrc, '_0x77378909', '_0x00000100', MULTI_IN1_BE,
    garages.map(g => ({ shapeKeyBe: MULTI_IN1_BE, newKeyBe: g.hashes.in1Be, newKeyU32: g.hashes.in1U32 })));
  outPrc = insertPriceItemsBatch(outPrc, '_0x77378909', '_0x00000100', MULTI_IN2_BE,
    garages.map(g => ({ shapeKeyBe: MULTI_IN2_BE, newKeyBe: g.hashes.in2Be, newKeyU32: g.hashes.in2U32 })));
  outPrc = insertPriceItemsBatch(outPrc, '_0x77378909', '_0x00000100', ATL_PROP_BE,
    garages.map(g => ({
      shapeKeyBe: MULTI_PROP_BE,
      newKeyBe:   g.hashes.propBe,
      newKeyU32:  g.hashes.propU32,
      transform:  s => s.replaceAll(MULTI_IN1_BE, g.hashes.in1Be).replaceAll(MULTI_IN2_BE, g.hashes.in2Be),
    })));

  // 2B: _0x11F28028 — custom price per garage!
  outPrc = insertPriceItemsBatch(outPrc, '_0x11F28028', '_0x00000101', ATL_PROP_BE,
    garages.map(g => ({
      shapeKeyBe: ATL_PROP_BE,
      newKeyBe:   g.hashes.propBe,
      newKeyU32:  g.hashes.propU32,
      transform:  s => s.replace(
        /(<_0xD3B360C4>0x7C407083<\/_0xD3B360C4>\r?\n[ \t]*<_0x9EA8B8F4>)\d+(<\/_0x9EA8B8F4>)/,
        `$1${g.price}$2`
      ),
    })));

  // 2C: _0x83866ADB — price category
  outPrc = insertPriceItemsBatch(outPrc, '_0x83866ADB', '_0x00000103', ATL_PROP_BE,
    garages.map(g => ({ shapeKeyBe: ATL_PROP_BE, newKeyBe: g.hashes.propBe, newKeyU32: g.hashes.propU32 })));

  console.log(`  [2] catalog_price_sp +${garages.length} garaj (ozel fiyatlar uygulandi)`);
  fs.writeFileSync(outXml.prc, outPrc, 'utf8');
}

// ===========================================================================
// 3. CATALOG_UNLOCKS_SP
// ===========================================================================
{
  const unl = unlRaw.split(/(?<=\n)/);
  const hit = unl.findIndex(l => l.trim() === `<Item>${ATL_PROP_BE}</Item>`);
  if (hit < 0) throw new Error('catalog_unlocks_sp: Atlantic Court yok!');
  const nl = unl[hit].endsWith('\r\n') ? '\r\n' : '\n';
  const pad = ' '.repeat(indent(unl[hit]));
  const inserted = garages.map(g => `${pad}<Item new="1">${g.hashes.propBe}</Item>${nl}`);
  const c = incParentN(unl, hit, indent(unl[hit]), garages.length);
  unl.splice(hit + 1, 0, ...inserted);
  fs.writeFileSync(outXml.unl, unl.join(''), 'utf8');
  console.log(`  [3] catalog_unlocks_sp +${garages.length} | n: ${c.oldN} -> ${c.newN}`);
}

// ===========================================================================
// 4. REALESTATE_DATA (exact 1..10 slots per garage + v1.0.2 verified structure)
// ===========================================================================
{
  const rea = reaRaw.split(/(?<=\n)/);
  const multiHit = rea.findIndex(l => l.trim() === `<_0x6098A50E>${MULTI_REA_BE}</_0x6098A50E>`);
  if (multiHit < 0) throw new Error(`realestate_data: ${MULTI_REA_BE} yok!`);
  const { s: ms, e: me } = findEnclosingItem(rea, multiHit, '<Item type="_0x00000100">');
  const multiBlock = rea.slice(ms, me + 1);
  const nl = multiBlock[0].endsWith('\r\n') ? '\r\n' : '\n';

  const setTagIn = (arr, start, end, tag, val) => {
    for (let i = start; i <= end; i++) {
      if (arr[i].trim().startsWith('<' + tag + '>')) {
        arr[i] = ' '.repeat(indent(arr[i])) + `<${tag}>${val}</${tag}>` + nl;
        return true;
      }
    }
    return false;
  };

  function buildReaBlock(g) {
    const clone = multiBlock.slice();
    clone[0] = addNewAttr(clone[0]);

    setTagIn(clone, 0, clone.length - 1, '_0x6098A50E', g.hashes.reaBe);
    setTagIn(clone, 0, clone.length - 1, '_0x18C30179', g.hashes.propBe);

    // Header tags matching proven v1.0.2 garage structure (04000000, garage labels, tag 0xE658D696)
    for (let i = 0; i < clone.length; i++) {
      if (clone[i].includes('<_0x838F54A2 hex="1">05000000</_0x838F54A2>')) {
        clone[i] = clone[i].replace('05000000', '04000000');
      } else if (clone[i].includes('</_0x7FE2DFEF>')) {
        clone[i] = ' '.repeat(indent(clone[i])) + '<_0x7FE2DFEF>0xAFFB0292</_0x7FE2DFEF>' + nl;
      } else if (clone[i].includes('</_0x391BC6EF>')) {
        clone[i] = ' '.repeat(indent(clone[i])) + '<_0x391BC6EF>0xAFFB0292</_0x391BC6EF>' + nl;
      } else if (clone[i].includes('</_0x1762FD81>')) {
        clone[i] = ' '.repeat(indent(clone[i])) + '<_0x1762FD81>0x6D3A7D5A</_0x1762FD81>' + nl;
      } else if (clone[i].trim() === '<Item>0x00E20442</Item>') {
        clone[i] = clone[i].replace('0x00E20442', '0xE658D696');
      }
    }

    const ptStart = clone.findIndex(l => l.trim().startsWith('<_0xC24408FC '));
    const ptEnd   = clone.findIndex((l, i) => i > ptStart && l.trim() === '</_0xC24408FC>');
    const centerPos = `${fmt(g.center.x)}, ${fmt(g.center.y)}, ${fmt(g.center.z)}, ${fmt(g.center.x)}`;

    // Parse all 21 _0xC2801431 point blocks from 0xE8E19F36 (keeping n="21" exact for vicerpf PSIN shape!)
    const pointBlocks = [];
    let cur = ptStart + 1;
    while (cur < ptEnd) {
      if (clone[cur].trim().startsWith('<Item type="_0xC2801431"')) {
        const pInd = indent(clone[cur]);
        let pe = cur + 1;
        while (pe < ptEnd && !(clone[pe].trim() === '</Item>' && indent(clone[pe]) === pInd)) pe++;
        pointBlocks.push(clone.slice(cur, pe + 1));
        cur = pe + 1;
      } else {
        cur++;
      }
    }
    if (pointBlocks.length !== 21) {
      throw new Error(`realestate_data: 0xE8E19F36 icinde 21 yerine ${pointBlocks.length} nokta bulundu!`);
    }

    // First normalize all 21 points to clean non-vehicle template centered on g.center
    // Neutralize foreign donor doors (-1091027173), donor volumes (-1742163937), safehouse delivery points (-1928186417),
    // and donor sub-volumes so T12555 never registers phantom donor doors (arg0.f_120/f_128) or extra arg0.f_8 entries!
    let pt98Fixed = false;
    for (let pi = 0; pi < pointBlocks.length; pi++) {
      const b = pointBlocks[pi];
      const joined = b.join('');
      if (pi === 0) {
        setTagIn(b, 0, b.length - 1, '_0xACEC22BE', '0x6AFFE656');
        setTagIn(b, 0, b.length - 1, '_0x2B2A27A2', '0x00000000');
        setTagIn(b, 0, b.length - 1, '_0x7303AB6C', '489688779');
        setTagIn(b, 0, b.length - 1, '_0xB1D96D6F', '0');
      } else if (!pt98Fixed && (joined.includes('<_0xACEC22BE>0xB6562882</_0xACEC22BE>') || joined.includes('<_0xACEC22BE>0x98C52740</_0xACEC22BE>'))) {
        pt98Fixed = true;
        setTagIn(b, 0, b.length - 1, '_0xACEC22BE', '0x98C52740');
        setTagIn(b, 0, b.length - 1, '_0x2B2A27A2', '0x00000000');
        setTagIn(b, 0, b.length - 1, '_0x7303AB6C', '-2090789634');
        setTagIn(b, 0, b.length - 1, '_0xB1D96D6F', '0');
      } else {
        setTagIn(b, 0, b.length - 1, '_0xACEC22BE', '0xFC719D03');
        setTagIn(b, 0, b.length - 1, '_0x2B2A27A2', '0x00000000');
        setTagIn(b, 0, b.length - 1, '_0xE8ABC762', '0');
        setTagIn(b, 0, b.length - 1, '_0x7303AB6C', '400327290');
        setTagIn(b, 0, b.length - 1, '_0xB1D96D6F', '0');
        setTagIn(b, 0, b.length - 1, '_0x347751D3', '0x00000000');
        for (let k = 0; k < b.length; k++) {
          if (b[k].includes('<_0x6FE40549 hex="1">')) {
            b[k] = ' '.repeat(indent(b[k])) + '<_0x6FE40549 hex="1">00000000</_0x6FE40549>' + nl;
          }
        }
      }
      for (let k = 0; k < b.length; k++) {
        if (b[k].trim().startsWith('<_0x0C928991>') && !b[k].includes('>0, 0, 0, 0<')) {
          b[k] = ' '.repeat(indent(b[k])) + `<_0x0C928991>${centerPos}</_0x0C928991>` + nl;
        }
      }
    }

    // 10 assignable vehicle slot positions inside n="21" (indices 7,8,9,14,15 match live v1.0.2 5-slot layout!)
    const slotPositions = [7, 8, 9, 14, 15, 16, 10, 11, 12, 13];
    const activePosSet = new Set(slotPositions.slice(0, g.slots.length));

    // Neutralize any unused slot positions that were vehicle slots in 0xE8E19F36
    for (const pi of slotPositions) {
      if (activePosSet.has(pi)) continue;
      const b = pointBlocks[pi];
      const joined = b.join('');
      if (joined.includes('<_0x7303AB6C>1251157951</_0x7303AB6C>')) {
        setTagIn(b, 0, b.length - 1, '_0xACEC22BE', '0xFC719D03');
        setTagIn(b, 0, b.length - 1, '_0x2B2A27A2', '0x00000000');
        setTagIn(b, 0, b.length - 1, '_0xE8ABC762', '0');
        setTagIn(b, 0, b.length - 1, '_0x7303AB6C', '400327290');
        setTagIn(b, 0, b.length - 1, '_0x347751D3', '0x00000000');
        for (let k = 0; k < b.length; k++) {
          if (b[k].includes('<_0x6FE40549 hex="1">')) {
            b[k] = ' '.repeat(indent(b[k])) + '<_0x6FE40549 hex="1">00000000</_0x6FE40549>' + nl;
          }
        }
      }
    }

    // Write exact g.slots.length (1..10) active vehicle slots
    for (let k = 0; k < g.slots.length; k++) {
      const pi = slotPositions[k];
      const sl = g.slots[k];
      const vb = pointBlocks[pi];
      const slPos = `${fmt(sl.x)}, ${fmt(sl.y)}, ${fmt(sl.z)}, ${fmt(sl.x)}`;
      setTagIn(vb, 0, vb.length - 1, '_0xACEC22BE', OFFICIAL_SLOTS[k]);
      setTagIn(vb, 0, vb.length - 1, '_0x2B2A27A2', u32ToBe((g.hashes.slotVolBase + k) >>> 0));
      setTagIn(vb, 0, vb.length - 1, '_0x0C928991', slPos);
      setTagIn(vb, 0, vb.length - 1, '_0xE8ABC762', fmt(sl.heading_rad));
      setTagIn(vb, 0, vb.length - 1, '_0x7303AB6C', '1251157951');
      setTagIn(vb, 0, vb.length - 1, '_0xB1D96D6F', '0');
      setTagIn(vb, 0, vb.length - 1, '_0x347751D3', '0x00000000');
      for (let i = 0; i < vb.length; i++) {
        if (vb[i].includes('<_0x6FE40549 hex="1">')) {
          vb[i] = ' '.repeat(indent(vb[i])) + '<_0x6FE40549 hex="1">01000000</_0x6FE40549>' + nl;
        }
      }
    }

    const flatLines = [];
    for (const p of pointBlocks) flatLines.push(...p);
    clone.splice(ptStart + 1, ptEnd - ptStart - 1, ...flatLines);
    return clone;
  }

  const atlHit = rea.findIndex(l => l.trim() === `<_0x6098A50E>${ATL_REA_BE}</_0x6098A50E>`);
  const { s: as, e: ae, ind: aInd } = findEnclosingItem(rea, atlHit, '<Item type="_0x00000100">');
  checkNextKeyBe(rea, ae, aInd, garages[garages.length - 1].hashes.reaU32, 'REALESTATE');

  const inserted = [];
  for (const g of garages) inserted.push(...buildReaBlock(g));
  const c = incParentN(rea, as, aInd, garages.length);
  rea.splice(ae + 1, 0, ...inserted);
  fs.writeFileSync(outXml.rea, rea.join(''), 'utf8');
  console.log(`  [4] realestate_data +${garages.length} | mulk n: ${c.oldN} -> ${c.newN}`);
}

// ===========================================================================
// 5. CATALOG_AWARDS_SP
// ===========================================================================
{
  const awd = awdRaw.split(/(?<=\n)/);
  const hits = [];
  for (let i = 0; i < awd.length; i++) {
    if (awd[i].trim() === `<kEY>${ATL_PROP_BE}</kEY>` && i > 0 && awd[i - 1].trim() === '<Item type="_0x283BC1D8">') {
      hits.push(i);
    }
  }
  for (let idx = hits.length - 1; idx >= 0; idx--) {
    const { s, e, ind } = findEnclosingItem(awd, hits[idx], '<Item type="_0x283BC1D8">');
    const base = awd.slice(s, e + 1);
    const inserted = [];
    for (const g of garages) {
      const clone = base.map(l => l.replaceAll(ATL_PROP_BE, g.hashes.propBe));
      clone[0] = addNewAttr(clone[0]);
      inserted.push(...clone);
    }
    incParentN(awd, s, ind, garages.length);
    awd.splice(e + 1, 0, ...inserted);
  }
  fs.writeFileSync(outXml.awd, awd.join(''), 'utf8');
  console.log(`  [5] catalog_awards_sp +${garages.length} (${hits.length} bolum)`);
}

// ===========================================================================
// 6. 4d8357e43697c761.zmt (Discovery / Ownership mapping)
// ===========================================================================
{
  const own = ownRaw.split(/(?<=\n)/);
  const hit = own.findIndex(l => l.trim() === `<_0xE0C9ED17>${ATL_PROP_BE}</_0xE0C9ED17>`);
  const { s, e, ind } = findEnclosingItem(own, hit, '<Item type="_0x00000100">');
  checkNextKeyBe(own, e, ind, garages[garages.length - 1].hashes.ownU32, 'OWN_4D83');
  const base = own.slice(s, e + 1);
  const inserted = [];
  for (const g of garages) {
    const clone = base.map(l =>
      l.replaceAll(DONOR_OWN_BE, g.hashes.ownBe)
       .replaceAll(ATL_PROP_BE,  g.hashes.propBe)
       .replaceAll(ATL_REA_BE,   g.hashes.reaBe)
    );
    clone[0] = addNewAttr(clone[0]);
    inserted.push(...clone);
  }
  const c = incParentN(own, s, ind, garages.length);
  own.splice(e + 1, 0, ...inserted);
  fs.writeFileSync(outXml.own, own.join(''), 'utf8');
  console.log(`  [6] 4d8357e43697c761 +${garages.length} | n: ${c.oldN} -> ${c.newN}`);
}

// ===========================================================================
// 7. 87b4d574e51be485.zmt (Gamemode real-estate registry)
// ===========================================================================
{
  const gm = gmRaw.split(/(?<=\n)/);
  const hit = gm.findIndex(l => l.trim() === `<Item key="${ATL_REA_BE}">`);
  if (hit < 0) throw new Error('87b4d574e51be485: Atlantic Court yok!');
  const ind = indent(gm[hit]);
  let e = hit + 1;
  while (e < gm.length && !(gm[e].trim() === '</Item>' && indent(gm[e]) === ind)) e++;
  const base = gm.slice(hit, e + 1);
  const inserted = [];
  for (const g of garages) {
    const clone = base.map(l => l.replaceAll(ATL_REA_BE, g.hashes.reaBe));
    clone[0] = addNewAttr(clone[0]);
    inserted.push(...clone);
  }
  incParentN(gm, hit, ind, garages.length, true);
  gm.splice(e + 1, 0, ...inserted);
  fs.writeFileSync(outXml.gm, gm.join(''), 'utf8');
  console.log(`  [7] 87b4d574e51be485 +${garages.length}`);
}

// ===========================================================================
// 8. Generate C++ Header (src/garages_generated.hpp)
// ===========================================================================
{
  const lines = [];
  lines.push('// AUTO-GENERATED by tools/build_leonida_garages.js — DO NOT EDIT MANUALLY');
  lines.push('#pragma once');
  lines.push('');
  lines.push('#include <array>');
  lines.push('#include <cstddef>');
  lines.push('#include <cstdint>');
  lines.push('');
  lines.push('namespace leonida {');
  lines.push('');
  lines.push('struct SlotPos { float x, y, z; };');
  lines.push(`constexpr size_t kMaxSlotsPerGarage = ${MAX_SLOTS_PER_GARAGE};`);
  lines.push(`constexpr size_t kGarageCount = ${garages.length};`);
  lines.push('');
  lines.push('struct GarageConfig {');
  lines.push('    const char* id;');
  lines.push('    const char* name;');
  lines.push('    uint32_t prop_hash;');
  lines.push('    uint32_t in1_hash;');
  lines.push('    uint32_t in2_hash;');
  lines.push('    uint32_t rea_hash;');
  lines.push('    uint32_t slot_vol_base;');
  lines.push('    int32_t  slot_handle_base;');
  lines.push('    int      slot_count;');
  lines.push('    float    cx, cy, cz;');
  lines.push('    float    int_min_x, int_max_x;');
  lines.push('    float    int_min_y, int_max_y;');
  lines.push('    float    int_min_z, int_max_z;');
  lines.push('    std::array<SlotPos, kMaxSlotsPerGarage> slots;');
  lines.push('};');
  lines.push('');
  lines.push('constexpr std::array<GarageConfig, kGarageCount> kGarages = {{');
  for (const g of garages) {
    lines.push('    {');
    lines.push(`        "${cEscape(g.id)}", "${cEscape(g.name)}",`);
    lines.push(`        ${g.hashes.propBe}u, ${g.hashes.in1Be}u, ${g.hashes.in2Be}u, ${g.hashes.reaBe}u,`);
    lines.push(`        ${g.hashes.slotVolBaseBe}u, static_cast<int32_t>(${g.hashes.slotHandleBaseBe}u), ${g.slots.length},`);
    lines.push(`        ${fmtF(g.center.x)}, ${fmtF(g.center.y)}, ${fmtF(g.center.z)},`);
    lines.push(`        ${fmtF(g.interior_aabb.min[0])}, ${fmtF(g.interior_aabb.max[0])},`);
    lines.push(`        ${fmtF(g.interior_aabb.min[1])}, ${fmtF(g.interior_aabb.max[1])},`);
    lines.push(`        ${fmtF(g.interior_aabb.min[2])}, ${fmtF(g.interior_aabb.max[2])},`);
    lines.push('        {{');
    for (let k = 0; k < MAX_SLOTS_PER_GARAGE; k++) {
      const sl = g.slots[k] || { x: 0, y: 0, z: 0 };
      lines.push(`            { ${fmtF(sl.x)}, ${fmtF(sl.y)}, ${fmtF(sl.z)} },`);
    }
    lines.push('        }}');
    lines.push('    },');
  }
  lines.push('}};');
  lines.push('');
  lines.push('} // namespace leonida');
  lines.push('');

  fs.mkdirSync(path.dirname(CPP_GEN_PATH), { recursive: true });
  fs.writeFileSync(CPP_GEN_PATH, lines.join('\n'), 'utf8');
  console.log(`  [8] C++ header uretildi: ${CPP_GEN_PATH} (${garages.length} garaj)`);
}

// ===========================================================================
// 9. Generate Multi-Garage Luau Script (out/scripts/leonida_garages.luau)
// ===========================================================================
if (fs.existsSync(LUAU_TMPL)) {
  const tmpl = fs.readFileSync(LUAU_TMPL, 'utf8');
  const luaLines = [];
  luaLines.push('local GARAGES = {');
  for (const g of garages) {
    luaLines.push('    {');
    luaLines.push(`        idx = ${g.index},`);
    luaLines.push(`        id = "${luaEscape(g.id)}",`);
    luaLines.push(`        name = "${luaEscape(g.name)}",`);
    luaLines.push(`        prop = ${g.hashes.propBe},`);
    luaLines.push(`        loc = ${g.hashes.reaBe},`);
    luaLines.push(`        cx = ${fmt(g.center.x)}, cy = ${fmt(g.center.y)}, cz = ${fmt(g.center.z)},`);
    luaLines.push(`        vol_cx = ${fmt(g.npc_block.center[0])}, vol_cy = ${fmt(g.npc_block.center[1])}, vol_cz = ${fmt(g.npc_block.center[2])},`);
    luaLines.push(`        vol_sx = ${fmt(g.npc_block.size[0])}, vol_sy = ${fmt(g.npc_block.size[1])}, vol_sz = ${fmt(g.npc_block.size[2])},`);
    luaLines.push(`        min_x = ${fmt(g.npc_block.min[0])}, min_y = ${fmt(g.npc_block.min[1])}, min_z = ${fmt(g.npc_block.min[2])},`);
    luaLines.push(`        max_x = ${fmt(g.npc_block.max[0])}, max_y = ${fmt(g.npc_block.max[1])}, max_z = ${fmt(g.npc_block.max[2])},`);
    luaLines.push(`        r_ext = ${fmt(g.zone_radii.extended)}, r_prop = ${fmt(g.zone_radii.property)}, r_int = ${fmt(g.zone_radii.interior)},`);
    luaLines.push(`        z_ref = ${fmt(g.zone_radii.z_ref)}, z_tol = ${fmt(g.zone_radii.z_tol)},`);
    luaLines.push('        slots = {');
    for (const sl of g.slots) {
      luaLines.push(`            { ${fmt(sl.x)}, ${fmt(sl.y)}, ${fmt(sl.z)} },`);
    }
    luaLines.push('        },');
    luaLines.push('    },');
  }
  luaLines.push('}');

  const marker = '-- __LEONIDA_GARAGES_TABLE__';
  if (!tmpl.includes(marker)) throw new Error(`Luau sablonunda '${marker}' bulunamadi!`);
  const outLuau = tmpl.replace(marker, luaLines.join('\n')).replace(/^\uFEFF/, '');
  const outLuauPath = path.join(OUT_ROOT, 'scripts', 'leonida_garages.luau');
  fs.mkdirSync(path.dirname(outLuauPath), { recursive: true });
  fs.writeFileSync(outLuauPath, outLuau, 'utf8');
  console.log(`  [9] Luau betigi uretildi: ${outLuauPath}`);
} else {
  console.log(`  [9] Luau sablonu henuz yok (atlandi): ${LUAU_TMPL}`);
}

// ===========================================================================
// 10. Optional: vicerpf mod check + mod pack --loose --layer vodka
// ===========================================================================
if (DO_PACK) {
  if (!fs.existsSync(VICERPF_EXE)) throw new Error(`vicerpf bulunamadi: ${VICERPF_EXE}`);
  if (!fs.existsSync(GAME_DIR)) throw new Error(`Oyun klasoru bulunamadi: ${GAME_DIR}`);
  const looseOut = path.join(OUT_ROOT, 'mods', 'loose', 'leonida-garages');
  if (fs.existsSync(looseOut)) fs.rmSync(looseOut, { recursive: true, force: true });
  fs.mkdirSync(looseOut, { recursive: true });

  console.log('  [10a] vicerpf mod check calistiriliyor...');
  execFileSync(VICERPF_EXE, ['mod', 'check', '--layer', 'vodka', GAME_DIR, xmlStage], { stdio: 'inherit' });

  console.log('  [10b] vicerpf mod pack --loose calistiriliyor...');
  execFileSync(VICERPF_EXE, ['mod', 'pack', '--loose', '--layer', 'vodka', '--out', looseOut, GAME_DIR, xmlStage], { stdio: 'inherit' });
  console.log(`  [OK] Loose dosyalar paketlendi: ${looseOut}`);
}

console.log('=== BUILD TAMAMLANDI ===');
