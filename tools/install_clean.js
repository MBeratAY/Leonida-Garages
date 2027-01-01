'use strict';
const fs = require('fs');
const path = require('path');
const readline = require('readline');
const { spawnSync } = require('child_process');

const rootDir  = path.resolve(__dirname, '..');
const vodkaDir = process.argv[2] || path.join(process.env.LOCALAPPDATA || '', 'VODKA');
const rl = readline.createInterface({ input: process.stdin, output: process.stdout });
const ask = q => new Promise(res => rl.question(q, ans => res(ans.trim().replace(/^"(.*)"$/, '$1'))));

function findInPath(exeName) {
  const r = spawnSync('where', [exeName], { encoding: 'utf8' });
  if (r.status === 0 && r.stdout) {
    const first = r.stdout.split(/\r?\n/).map(s => s.trim()).find(Boolean);
    if (first && fs.existsSync(first)) return first;
  }
  return null;
}

function findFileRecursive(dir, fileName) {
  if (!fs.existsSync(dir)) return null;
  for (const e of fs.readdirSync(dir, { withFileTypes: true })) {
    const p = path.join(dir, e.name);
    if (e.isDirectory()) {
      const hit = findFileRecursive(p, fileName);
      if (hit) return hit;
    } else if (e.name.toLowerCase() === fileName.toLowerCase()) {
      return p;
    }
  }
  return null;
}

function copyDirRecursive(src, dst) {
  fs.mkdirSync(dst, { recursive: true });
  for (const e of fs.readdirSync(src, { withFileTypes: true })) {
    const sp = path.join(src, e.name);
    const dp = path.join(dst, e.name);
    if (e.isDirectory()) copyDirRecursive(sp, dp);
    else fs.copyFileSync(sp, dp);
  }
}

async function main() {
  // 1. GTA VI Game klasorunu bul
  const defaultGameCands = [
    path.join(process.env.USERPROFILE || '', 'Downloads', 'GTA6', 'Game'),
    'C:\\GTA6\\Game',
    'D:\\GTA6\\Game',
  ];
  let gameDir = defaultGameCands.find(d => fs.existsSync(path.join(d, 'game_scarlett_master.exe')));
  if (gameDir) {
    console.log(`[BULUNDU] Oyun klasoru: ${gameDir}`);
    const override = await ask('Farkli bir Game klasoru kullanmak isterseniz yapistirin (ayni kalsin: Enter): ');
    if (override) gameDir = override;
  } else {
    gameDir = await ask('GTA VI "Game" klasorunun tam yolunu yapistirin (game_scarlett_master.exe iceren): ');
  }
  const gameExe = path.join(gameDir, 'game_scarlett_master.exe');
  if (!fs.existsSync(gameExe)) {
    throw new Error(`game_scarlett_master.exe bulunamadi: ${gameExe}`);
  }

  // 2. vicerpf.exe yolunu bul
  const defaultVicerpfCands = [
    path.join(rootDir, 'tools', 'vicerpf.exe'),
    path.join(rootDir, 'vicerpf.exe'),
    'C:\\GTA6_GarajMod\\tools\\vicerpf_016\\vicerpf.exe',
    findInPath('vicerpf.exe'),
  ].filter(Boolean);
  let vicerpf = defaultVicerpfCands.find(p => fs.existsSync(p));
  if (vicerpf) {
    console.log(`[BULUNDU] vicerpf.exe: ${vicerpf}`);
  } else {
    vicerpf = await ask('vicerpf.exe (v0.16+) tam yolunu yapistirin: ');
  }
  if (!vicerpf || !fs.existsSync(vicerpf)) {
    throw new Error(`vicerpf.exe bulunamadi: ${vicerpf}`);
  }
  rl.close();

  const workDir    = path.join(rootDir, '_work_install');
  const cleanRoot  = path.join(workDir, 'clean');
  const outDir     = path.join(workDir, 'out');
  const vodkaLoose = path.join(vodkaDir, 'mods', 'loose', 'leonida-garages');

  fs.rmSync(workDir, { recursive: true, force: true });
  fs.mkdirSync(cleanRoot, { recursive: true });

  // 3. 7 temiz vanilla XML dosyasini oyundan cikar
  console.log('\n[1/4] Temiz oyun XML dosyalari cikariliyor...');
  const vanillaTargets = [
    ['cat', 'pack/story000/story000.rpf/data/itemdatabase/catalog_sp.rpf/catalog_sp.zmt'],
    ['prc', 'pack/story000/story000.rpf/data/itemdatabase/catalog_price_sp.rpf/catalog_price_sp.zmt'],
    ['unl', 'pack/story000/story000.rpf/data/itemdatabase/catalog_unlocks_sp.zmt'],
    ['awd', 'pack/story000/story000.rpf/data/itemdatabase/catalog_awards_sp.rpf/catalog_awards_sp.zmt'],
    ['rea', 'pack/story000/story000.rpf/levels/americas/script_data.rpf/realestate_data.zmt'],
    ['own', 'pack/story000/story000.rpf/levels/americas/script_data.rpf/4d8357e43697c761.zmt'],
    ['gm',  'pack/story000/story000.rpf/levels/americas/systems_gamemode_data/systems_gamemode_story000_data.rpf/87b4d574e51be485.zmt'],
  ];
  for (const [sub, rel] of vanillaTargets) {
    const subOut = path.join(cleanRoot, sub);
    fs.mkdirSync(subOut, { recursive: true });
    const r = spawnSync(vicerpf, ['--exe', gameExe, 'convert', '--overwrite', '-o', subOut, `${gameDir}/${rel}`], { encoding: 'utf8', timeout: 60000 });
    if (r.status !== 0) {
      throw new Error(`XML cikarma hatasi (${sub}): ${(r.stderr || r.stdout || '').trim()}`);
    }
  }

  // 4. build_leonida_garages.js --pack calistir
  console.log('[2/4] Garaj verileri yerel olarak derleniyor...');
  const buildJs = path.join(rootDir, 'tools', 'build_leonida_garages.js');
  const rBuild = spawnSync(
    process.execPath,
    [buildJs, '--config', path.join(rootDir, 'config', 'garages.json'), '--out', outDir, '--game', gameDir, '--vicerpf', vicerpf, '--pack'],
    { stdio: 'inherit', env: { ...process.env, LEONIDA_CLEAN_ROOT: cleanRoot }, timeout: 180000 }
  );
  if (rBuild.status !== 0) throw new Error('build_leonida_garages.js basarisiz!');

  // Uretilen story000 loose dosyalarini VODKA mods\loose\leonida-garages altina kopyala
  const builtScriptRpf = findFileRecursive(outDir, 'script_data.rpf');
  if (!builtScriptRpf) throw new Error('Derlenen script_data.rpf bulunamadi!');
  const builtStoryDir = path.resolve(builtScriptRpf, '..', '..', '..'); // .../story000
  fs.rmSync(vodkaLoose, { recursive: true, force: true });
  copyDirRecursive(builtStoryDir, path.join(vodkaLoose, 'story000'));

  // 5. 4 fotografi ttdb_ui.ttpf ve script_data.rpf icine gom
  console.log('[3/4] 4 ilan fotografi yerel ttdb_ui.ttpf deposuna gomuluyor (~15-30 sn)...');
  const ownXml = findFileRecursive(path.join(outDir, 'xml_stage'), '4d8357e43697c761.zmt.xml');
  if (!ownXml) throw new Error('4d8357e43697c761.zmt.xml bulunamadi!');
  const liveRpf = path.join(vodkaLoose, 'story000', 'levels', 'americas', 'script_data.rpf');
  const packPhotosJs = path.join(rootDir, 'tools', 'pack_photos.js');

  const rPhoto = spawnSync(
    process.execPath,
    [
      packPhotosJs,
      vicerpf,
      gameDir,
      gameExe,
      path.join(rootDir, 'assets', 'ocean_beach_garage'),
      ownXml,
      liveRpf,
      path.join(workDir, 'photo_stage'),
      path.join(workDir, 'photo_loose_out'),
      vodkaLoose,
      path.join(workDir, 'pack_photos.log'),
    ],
    { stdio: 'inherit', timeout: 240000 }
  );
  if (rPhoto.status !== 0) throw new Error('pack_photos.js basarisiz!');

  // 6. ASI ve Luau kopyala + gecici klasoru temizle
  console.log('[4/4] Plugin ve script dosyalari kopyalaniyor...');
  fs.mkdirSync(path.join(vodkaDir, 'plugins'), { recursive: true });
  fs.mkdirSync(path.join(vodkaDir, 'scripts'), { recursive: true });
  fs.copyFileSync(path.join(rootDir, 'plugins', 'Garaj28Unlock.asi'), path.join(vodkaDir, 'plugins', 'Garaj28Unlock.asi'));
  fs.copyFileSync(path.join(rootDir, 'scripts', 'leonida_garages.luau'), path.join(vodkaDir, 'scripts', 'leonida_garages.luau'));

  fs.rmSync(workDir, { recursive: true, force: true });

  if (!fs.existsSync(path.join(vodkaDir, 'mods', 'vicerpf_mods.dll'))) {
    console.log(`\n[UYARI] ${path.join(vodkaDir, 'mods', 'vicerpf_mods.dll')} bulunamadi! Loose modlarin acilmasi icin vicerpf-modloader gerekir.`);
  }
  console.log('\n=== CLEAN KURULUM BASARIYLA TAMAMLANDI! ===');
}

main().catch(err => {
  rl.close();
  console.error('\n[HATA]', err && err.message ? err.message : err);
  process.exit(1);
});