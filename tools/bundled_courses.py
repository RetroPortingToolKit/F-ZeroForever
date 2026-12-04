"""Stage community recordings and credits only; never export the builder's ROM."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from course_tool_paths import ROOT


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for flag in ('rom','out-dir','helpers-dir'):
        parser.add_argument('--'+flag,type=Path,required=True)
    parser.add_argument('--variant',choices=('with-msu','without-msu'),required=True)
    parser.add_argument('--input',action='append',default=[])
    args=parser.parse_args(); inputs=dict(item.split('=',1) for item in args.input)
    # --rom is part of the shared recipe interface, but its bytes are never
    # read here. Course extraction happens only in bundled_runtime on Play.
    packs=args.out_dir/'mods/bundled-music'
    if args.variant=='with-msu':
        with tempfile.TemporaryDirectory() as temp:
            work=Path(temp)
            for ident,script in [('cgp','import_cgp_music.py'),('astra-velocity','import_astra_velocity_music.py')]:
                source=work/ident
                subprocess.run([sys.executable,'-B',str(ROOT/'tools'/script),inputs[ident],
                    '--out',str(source)],check=True)
                target=packs/ident;target.parent.mkdir(parents=True,exist_ok=True)
                shutil.copytree(source,target)
                from hashlib import sha256
                hashes={path.name:sha256(path.read_bytes()).hexdigest() for path in target.iterdir() if path.is_file()}
                (target/'soundtrack-receipt.json').write_text(json.dumps(hashes,sort_keys=True)+'\n',encoding='utf-8')
    (args.out_dir/'mods').mkdir(parents=True,exist_ok=True)
    shutil.copy2(ROOT/'assets/track-packs/BS-Deluxe-credits.txt',args.out_dir/'mods/BS-Deluxe-credits.txt')
    (args.out_dir/'CREDITS.txt').write_text('F-Zero Forever\n\n'
        'CGP gameplay and vehicle artwork: Fennor Virastar, Worthy MF and the CGP contributors.\n'
        'MSU adapter source: Conn, Khilendel and Catador.\n'
        'Original credits: mods/packs/*/CREDITS.txt and mods/BS-Deluxe-credits.txt.\n'
        'Third-party software and font notices: licenses/.\n',encoding='utf-8')


if __name__=='__main__':main()
