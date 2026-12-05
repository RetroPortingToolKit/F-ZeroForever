"""Prepare optional included courses from the player's original image."""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import uuid
from bundled_content import BUNDLED_PACK_IDS, write_index
from course_tool_paths import ROOT
from export_runtime_packs import export_pack
from parse_track_pack import donor, fields
try:
    from content_lock import exclusive_content_lock
    from content_progress import report_preparation_work
except ModuleNotFoundError:
    sys.path.append(str(Path(os.environ.get('SNESRECOMP_ROOT',ROOT/'snesrecomp'))/'tools'))
    from content_lock import exclusive_content_lock
    from content_progress import report_preparation_work

SCHEMA=3
STOCK='bf16c3c867c58e2ab061c70de9295b6930d63f29f81cc986f5ecae03e0ad18d2'
LABELS={'bower-league':'Bower League','cgp':'Community Grand Prix','max-league':'MAX League','astra-velocity':'Astra Velocity'}


def file_hash(path):
    with Path(path).open('rb') as source:return hashlib.file_digest(source,'sha256').hexdigest()


def atomic_json(path,value):
    pending=path.with_name(path.name+'-'+uuid.uuid4().hex)
    pending.write_text(json.dumps(value,sort_keys=True,indent=2)+'\n',encoding='utf-8')
    pending.replace(path)


def remove_backup(path):
    if not path.exists():return
    for item in [path,*path.rglob('*')]:
        if item.is_symlink() or getattr(item,'is_junction',lambda:False)():
            raise ValueError('Linked backup content is preserved')
    shutil.rmtree(path)


def write_status(mods,warnings):
    pending=mods/('.bundled-status-'+uuid.uuid4().hex+'.txt')
    pending.write_text('\n'.join(warnings)+'\n',encoding='utf-8')
    pending.replace(mods/'.bundled-status.txt')


def remove_stale_preparations(mods):
    # The process lock is held, so no live preparation owns these folders.
    reported=False
    for path in sorted(mods.glob('.included-courses-*')):
        if re.fullmatch(r'\.included-courses-[a-z0-9_]{8}',path.name):
            if not reported:report_preparation_work();reported=True
            remove_backup(path)


def prepare(stock_path,mods,helpers):
    mods=Path(mods).resolve();mods.mkdir(parents=True,exist_ok=True)
    with exclusive_content_lock(mods/'.bundled-preparation.lock'):
        try:
            remove_stale_preparations(mods)
            return prepare_locked(stock_path,mods,Path(helpers).resolve())
        except Exception:
            # An aborted attempt must not leave a receipt that skips its retry.
            try:(mods/'.bundled-runtime.json').unlink(missing_ok=True)
            except OSError:pass
            raise


def prepare_locked(stock_path,mods,helpers):
    stock=Path(stock_path).read_bytes()
    if len(stock)==0x80200:stock=stock[512:]
    if hashlib.sha256(stock).hexdigest()!=STOCK:raise ValueError('Choose the original F-Zero USA game image in the launcher.')
    suffix='.exe' if os.name=='nt' else ''
    exporter,inspector=(helpers/(name+suffix) for name in ('FZeroExportCourses','FZeroInspectPacks'))
    identity={'schema':SCHEMA,'stock':STOCK,'sources':{},'exporter':file_hash(exporter),'inspector':file_hash(inspector)}
    for folder in (ROOT/'assets/track-packs',ROOT/'examples/huckmine'):
        for path in sorted(folder.rglob('*')):
            if path.is_file():identity['sources'][path.relative_to(ROOT).as_posix()]=file_hash(path)
    music=mods/'bundled-music'
    for path in sorted(music.glob('*.receipt.json')):
        identity['sources']['music/'+path.name]=file_hash(path)
    receipt=mods/'.bundled-runtime.json'
    if receipt.is_file():
        try:
            saved=json.loads(receipt.read_text())
            if saved['identity']==identity and not saved.get('warnings') and all((mods/name).is_file() and (mods/name).stat().st_size==size for name,size in saved['files'].items()):
                write_status(mods,[])
                return {'status':'cached','files':len(saved['files']),'warnings':[]}
        except (ValueError,KeyError,OSError):pass
    report_preparation_work()
    receipt.unlink(missing_ok=True)
    index=mods/'.bundled-packs.json'
    original_index=index.read_bytes() if index.is_file() else None
    try:owned={item['id'] for item in json.loads(original_index)['packs']} if original_index else set()
    except (ValueError,KeyError):owned=set()
    warnings=[]
    with tempfile.TemporaryDirectory(prefix='.included-courses-',dir=mods) as temporary:
        work=Path(temporary);packs=work/'mods/packs';packs.mkdir(parents=True)
        prepared=[];expected={}
        for priority,ident in enumerate(BUNDLED_PACK_IDS):
            target=mods/'packs'/ident
            try:
                if target.exists() and ident not in owned:raise ValueError('Reserved name already used by custom content')
                base=ROOT/'assets/track-packs'/ident
                result=donor(stock,base.with_suffix('.bps').read_bytes())
                if hashlib.sha256(result).hexdigest()!=fields(base.with_suffix('.ini'))['target_sha256'][0]:raise ValueError('Course source identity differs')
                audit=export_pack(stock,result,base,packs/ident,exporter,priority)
                expected.update({ident+'/'+name:value for name,value in audit['record_hashes'].items()})
                prepared.append(ident)
            except Exception as error:
                print(f'{ident}: {error}',file=sys.stderr)
                if (packs/ident).exists():shutil.rmtree(packs/ident)
                warnings.append(LABELS[ident]+' courses are unavailable; stock courses remain available.')
        if prepared:
            actual=subprocess.check_output([str(inspector),'mods/packs'],cwd=work,text=True)
            decoded=dict(re.findall(r'^([^\s]+/[^\s]+) ([0-9a-f]{64})$',actual,re.MULTILINE))
            if decoded!=expected:raise ValueError('Included course preparation did not validate')
        for ident in ('cgp','astra-velocity'):
            if ident not in prepared or not (music/ident).is_dir():continue
            try:
                if ident=='cgp':
                    from import_cgp_music import stage_course_music
                    stage_course_music(music/ident,packs/ident)
                else:
                    from import_astra_velocity_music import stage_music
                    stage_music(music/ident,packs/ident)
            except Exception as error:
                print(f'{ident} music: {error}',file=sys.stderr)
                if (packs/ident/'music').exists():shutil.rmtree(packs/ident/'music')
                warnings.append(LABELS[ident]+' music is unavailable; original SNES audio remains available.')
        previous=work/'previous';previous.mkdir();published=[]
        (mods/'packs').mkdir(exist_ok=True)
        try:
            for ident in prepared:
                target=mods/'packs'/ident;backup=previous/ident
                if target.exists():target.rename(backup)
                published.append((ident,target,backup))
                (packs/ident).rename(target)
            included=[mods/'packs'/ident for ident in BUNDLED_PACK_IDS if (mods/'packs'/ident/'pack.json').is_file() and (ident in prepared or ident in owned)]
            write_index(mods,included)
            files={}
            for pack in included:
                for path in pack.rglob('*'):
                    if path.is_file():files[path.relative_to(mods).as_posix()]=path.stat().st_size
            if not warnings:atomic_json(receipt,{'identity':identity,'files':files,'warnings':[]})
        except Exception:
            for ident,target,backup in reversed(published):
                if target.exists():shutil.rmtree(target)
                if backup.exists():backup.rename(target)
            if original_index is not None:index.write_bytes(original_index)
            else:index.unlink(missing_ok=True)
            raise
        # Retain one previous generation, never a fresh UUID tree per update.
        backups=mods/'.bundled-backups';backups.mkdir(exist_ok=True)
        remove_backup(backups/'current')
        if any(previous.iterdir()):previous.rename(backups/'current')
        for old in backups.iterdir():
            if old.name=='current':continue
            for ident in BUNDLED_PACK_IDS:
                if re.fullmatch(re.escape(ident)+r'-[0-9a-f]{32}',old.name) and (old/'pack.json').is_file():
                    if json.loads((old/'pack.json').read_text()).get('id')==ident:remove_backup(old)
    write_status(mods,warnings)
    return {'status':'prepared','files':len(files),'warnings':warnings}
