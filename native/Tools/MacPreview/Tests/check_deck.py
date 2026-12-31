"""Exercise a QA-only Apple Silicon build in a new, disposable profile.

Build with AIRSHIFT_DECK_QA=1 in an empty, separate output directory. Test
publication uses a fake GitHub service compiled into that configuration.
No real profile, developer login or external network is required by these cases.
"""
from pathlib import Path
import argparse
import plistlib
import shutil
import subprocess as sp
import sys
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]

def samples(where):
    sys.path.insert(0, str(ROOT / 'Tools/Workshop'))
    from check import paint
    fixtures = where / 'Fixtures'
    fixtures.mkdir()
    livery = where / 'Profile/Liveries'
    livery.mkdir(parents=True)
    lab = where / 'Profile/MapLab'
    lab.mkdir()
    original = plistlib.dumps(paint(20), fmt=plistlib.FMT_BINARY)
    (livery / 'jet.airpaint').write_bytes(original)
    (fixtures / 'own.airpaint').write_bytes(original)
    (fixtures / 'new.airpaint').write_bytes(plistlib.dumps(paint(130), fmt=plistlib.FMT_BINARY))
    (fixtures / 'bad.airpaint').write_bytes(b'TEST')
    airport = ROOT / 'Examples/地图/霁岚机场.airmap'
    shutil.copyfile(airport, fixtures / 'airport.airmap')
    shutil.copyfile(airport, lab / 'project.airmap')
    (lab / 'disabled').write_text('Frost Bay\n')
    for filename, member in [('solo.zip','Solo.airmap'),('bad.zip','../Solo.airmap')]:
        with zipfile.ZipFile(fixtures / filename, 'w', zipfile.ZIP_DEFLATED) as archive:
            archive.write(airport, member)

def run(app, root, name, launches):
    profile = root / name
    profile.mkdir()
    (profile / '.airshift-test').touch()
    if name == 'workshop':
        samples(profile)
    deck = app / 'Contents/Resources/Deck'
    driver = (HERE / 'bootstrap.in.js').read_text()
    (deck / 'verify.js').write_text(driver.replace('// AIRSHIFT_TEST_CASE', (HERE / (name+'.js')).read_text()))
    index = deck / 'index.html'
    tag = '<script src="verify.js"></script>'
    html = index.read_text().replace(tag, '')
    index.write_text(html.replace('</body>', tag+'</body>'))
    sp.run(['codesign', '--force', '--sign', '-', '--timestamp=none', app],check=True)
    for n in range(launches):
        log = profile / f'run-{n+1}.log'
        with log.open('w') as file:
            r = sp.run([app / 'Contents/MacOS/Airshift',profile], stdout=file,stderr=sp.STDOUT,timeout=180)
        text = log.read_text()
        if r.returncode or '\nPASS ' not in text or any(key in text for key in ('FAIL ','DECK "JS error','DECK "Promise ')):
            sys.exit(text[-2500:] or 'Missing test result')
        print(name,n+1,text.strip().splitlines()[-1],flush=True)
    if name == 'workshop':
        for exported, original in [('Airshift-draft.airmap','airport.airmap'),('Airshift-vehicle-jet.airpaint','own.airpaint')]:
            if (profile / 'Exports' / exported).read_bytes() != (profile / 'Fixtures' / original).read_bytes():
                sys.exit('Exported file mismatch')
        if (profile / 'Profile/Liveries/jet.airpaint').read_bytes() != (profile / 'Fixtures/own.airpaint').read_bytes():
            sys.exit('Paint restore mismatch')
        print('PASS byte-identical map and paint export, previous paint restored',flush=True)

def main():
    args = argparse.ArgumentParser()
    args.add_argument('app',type=Path,help='QA build only')
    args.add_argument('--reports',type=Path,help='New destination for logs and window shots')
    a = args.parse_args()
    exe = (a.app / 'Contents/MacOS/Airshift').read_bytes()
    if not all(marker in exe for marker in (b'.airshift-test',b'No network in publish test')):
        sys.exit('This is not an isolated integration-test executable')
    if a.reports:
        a.reports.mkdir(parents=True,exist_ok=False)
    with tempfile.TemporaryDirectory(dir='/private/tmp',prefix='Airshift-Checks-') as tmp:
        root = Path(tmp)
        app = root / 'Airshift.app'
        shutil.copytree(a.app,app)
        for name,count in [('language',2),('controls',2),('flights',1),('workshop',1)]:
            try:
                run(app,root,name,count)
            finally:
                if a.reports:
                    folder = a.reports / name
                    folder.mkdir()
                    for file in (root / name).iterdir():
                        if file.is_file() and file.suffix in ('.png','.log'):
                            shutil.copy2(file,folder)
if __name__ == '__main__':
    main()
