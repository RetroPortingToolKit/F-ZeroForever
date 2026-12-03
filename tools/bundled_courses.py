"""F-Zero's content transform; the engine owns invocation and packaging."""
import argparse
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import zipfile
from bundled_content import BUNDLED_PACK_IDS, write_index
from export_runtime_packs import export_pack
from parse_track_pack import donor, fields
from course_tool_paths import ROOT


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for flag in ('rom','out-dir','helpers-dir'):
        parser.add_argument('--'+flag,type=Path,required=True)
    parser.add_argument('--variant',choices=('with-msu','without-msu'),required=True)
    parser.add_argument('--input',action='append',default=[])
    args=parser.parse_args(); inputs=dict(item.split('=',1) for item in args.input)
    stock=args.rom.read_bytes()
    if len(stock)==0x80200:stock=stock[512:]
    suffix='.exe' if os.name=='nt' else ''
    exporter=args.helpers_dir/('FZeroExportCourses'+suffix)
    packs=args.out_dir/'mods/packs'; expected={}
    for priority,ident in enumerate(BUNDLED_PACK_IDS):
        base=ROOT/'assets/track-packs'/ident
        result=donor(stock,base.with_suffix('.ips').read_bytes())
        metadata=fields(base.with_suffix('.ini'))
        from hashlib import sha256
        if sha256(result).hexdigest()!=metadata['target_sha256'][0]:
            raise ValueError('Course donor identity mismatch')
        audit=export_pack(stock,result,base,packs/ident,exporter,priority)
        expected.update({ident+'/'+name:value for name,value in audit['record_hashes'].items()})
    write_index(args.out_dir/'mods',[packs/ident for ident in BUNDLED_PACK_IDS])
    actual=subprocess.check_output([str(args.helpers_dir/('FZeroInspectPacks'+suffix)),
        'mods/packs'],cwd=args.out_dir,text=True)
    decoded=dict(re.findall(r'^([^\s]+/[^\s]+) ([0-9a-f]{64})$',actual,re.MULTILINE))
    if decoded!=expected:raise ValueError('Bundled course cache does not match extraction')
    if args.variant=='with-msu':
        with tempfile.TemporaryDirectory() as temp:
            work=Path(temp)
            for ident,script in [('cgp','import_cgp_music.py'),('astra-velocity','import_astra_velocity_music.py')]:
                source=work/ident
                subprocess.run([sys.executable,'-B',str(ROOT/'tools'/script),inputs[ident],
                    '--out',str(source)],check=True)
                subprocess.run([sys.executable,'-B',str(ROOT/'tools'/script),
                    '--stage-course-from',str(source),'--out',str(packs/ident)],check=True)
    if 'bs-deluxe' not in inputs:
        raise ValueError('The original BS Deluxe archive is required for its credits')
    with zipfile.ZipFile(inputs['bs-deluxe']) as archive:
        credits=archive.read('readme.txt')
    (args.out_dir/'mods/BS-Deluxe-credits.txt').write_bytes(credits)
    (args.out_dir/'CREDITS.txt').write_text('F-Zero Forever\n\n'
        'CGP gameplay and vehicle artwork: Fennor Virastar, Worthy MF and the CGP contributors.\n'
        'MSU adapter source: Conn, Khilendel and Catador.\n'
        'Original credits: mods/packs/*/CREDITS.txt and mods/BS-Deluxe-credits.txt.\n'
        'Third-party software and font notices: licenses/.\n',encoding='utf-8')


if __name__=='__main__':main()
