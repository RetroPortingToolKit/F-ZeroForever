"""Prepare included courses from the player's original image on first Play."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import uuid
from bundled_content import BUNDLED_PACK_IDS, write_index
from course_tool_paths import ROOT
from export_runtime_packs import export_pack
from parse_track_pack import donor, fields

SCHEMA = 1  # Bump when the transformation changes independently of its inputs.
STOCK = 'bf16c3c867c58e2ab061c70de9295b6930d63f29f81cc986f5ecae03e0ad18d2'


def file_hash(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def prepare(stock_path, mods, helpers):
    mods, helpers = Path(mods).resolve(), Path(helpers).resolve()
    stock = Path(stock_path).read_bytes()
    if len(stock) == 0x80200:
        stock = stock[512:]
    if hashlib.sha256(stock).hexdigest() != STOCK:
        raise ValueError('Choose the original F-Zero USA game image in the launcher.')
    suffix = '.exe' if os.name == 'nt' else ''
    exporter, inspector = (helpers / (name + suffix) for name in ('FZeroExportCourses', 'FZeroInspectPacks'))
    identity = {'schema': SCHEMA, 'stock': STOCK, 'sources': {},
                'exporter': file_hash(exporter), 'inspector': file_hash(inspector)}
    for folder in (ROOT / 'assets/track-packs', ROOT / 'examples/huckmine'):
        for path in sorted(folder.rglob('*')):
            if path.is_file():
                identity['sources'][path.relative_to(ROOT).as_posix()] = file_hash(path)
    music = mods / 'bundled-music'
    for path in sorted(music.glob('*/soundtrack-receipt.json')):
        identity['sources']['music/' + path.parent.name] = file_hash(path)
    receipt = mods / '.bundled-runtime.json'
    if receipt.is_file():
        saved = json.loads(receipt.read_text(encoding='utf-8'))
        if saved['identity'] == identity and all(
                (mods / name).is_file() and (mods / name).stat().st_size == size
                for name, size in saved['files'].items()):
            return {'status': 'cached', 'files': len(saved['files'])}
    mods.mkdir(parents=True, exist_ok=True)
    index = mods / '.bundled-packs.json'
    owned = {item['id'] for item in json.loads(index.read_text())['packs']} if index.is_file() else set()
    for ident in BUNDLED_PACK_IDS:
        if (mods / 'packs' / ident).exists() and ident not in owned:
            raise ValueError('A custom course pack uses the reserved included-pack name ' + ident + '.')
    with tempfile.TemporaryDirectory(prefix='.included-courses-', dir=mods) as temporary:
        work = Path(temporary)
        packs = work / 'mods/packs'
        expected = {}
        for priority, ident in enumerate(BUNDLED_PACK_IDS):
            base = ROOT / 'assets/track-packs' / ident
            result = donor(stock, base.with_suffix('.bps').read_bytes())
            if hashlib.sha256(result).hexdigest() != fields(base.with_suffix('.ini'))['target_sha256'][0]:
                raise ValueError('Included course source identity differs: ' + ident)
            audit = export_pack(stock, result, base, packs / ident, exporter, priority)
            expected.update({ident + '/' + name: value for name, value in audit['record_hashes'].items()})
        actual = subprocess.check_output([str(inspector), 'mods/packs'], cwd=work, text=True)
        decoded = dict(re.findall(r'^([^\s]+/[^\s]+) ([0-9a-f]{64})$', actual, re.MULTILINE))
        if decoded != expected:
            raise ValueError('Included course preparation did not validate.')
        if (music / 'cgp').is_dir():
            from import_cgp_music import stage_course_music
            stage_course_music(music / 'cgp', packs / 'cgp')
        if (music / 'astra-velocity').is_dir():
            from import_astra_velocity_music import stage_music
            stage_music(music / 'astra-velocity', packs / 'astra-velocity')
        # Publish only the four reserved included packs. Preserve old included
        # files in a backup; imported packs and every save stay untouched.
        (mods / 'packs').mkdir(exist_ok=True)
        for ident in BUNDLED_PACK_IDS:
            target = mods / 'packs' / ident
            backup = mods / '.bundled-backups' / (ident + '-' + uuid.uuid4().hex)
            if target.exists():
                backup.parent.mkdir(exist_ok=True)
                target.rename(backup)
            try:
                (packs / ident).rename(target)
            except Exception:
                if backup.exists() and not target.exists():
                    backup.rename(target)
                raise
        write_index(mods, [mods / 'packs' / ident for ident in BUNDLED_PACK_IDS])
        record = {'identity': identity, 'files': {}}
        for ident in BUNDLED_PACK_IDS:
            for path in (mods / 'packs' / ident).rglob('*'):
                if path.is_file():
                    record['files'][path.relative_to(mods).as_posix()] = path.stat().st_size
        pending = mods / ('.bundled-runtime-' + uuid.uuid4().hex + '.json')
        pending.write_text(json.dumps(record, sort_keys=True, indent=2) + '\n', encoding='utf-8')
        pending.replace(receipt)
    return {'status': 'prepared', 'files': len(record['files'])}
