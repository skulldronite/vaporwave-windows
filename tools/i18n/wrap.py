# Wraps the user-visible string literals of the sources in Tr(...) (and std::format in Fmt).
#   python tools/i18n/wrap.py            dry run: counts per file
#   python tools/i18n/wrap.py --apply    rewrite the files
import os, re, sys
sys.path.insert(0, os.path.dirname(__file__))
from classify import classify

SKIP_FILES = {  # developer tools, traces and code-only text
    'app/ui/WindowGallery.cpp', 'app/ui/WindowInternal.h', 'app/ui/WindowRender.cpp',
    'app/ui/WindowMessages.cpp', 'app/ui/WindowTimers.cpp', 'app/ui/WindowTrace.h',
    'app/gfx/LagLog.h', 'app/main.cpp', 'src/util/I18n.cpp', 'src/util/I18n.h',
    'app/ui/Automation.cpp', 'app/ui/AutomationProvider.cpp', 'app/ui/AutomationFragment.cpp',
    'src/audio/ExportNaming.cpp', 'src/platform/TaskbarButtons.cpp',
    'src/library/PadBindings.cpp', 'src/library/Shortcuts.cpp', 'src/library/UserData.cpp',
}
NARROW_FILES = {  # narrow (UTF-8) texts the user can read
    'app/core/Cover.cpp', 'app/ui/ArtistAlbums.cpp', 'app/ui/GroupsModel.cpp',
    'app/ui/PagesGroups.cpp', 'app/ui/PagesTracks.cpp', 'app/ui/TrackDetails.cpp',
    'app/ui/TrackList.h', 'app/ui/SettingsLibrary.cpp', 'app/core/TrackRecovery.cpp',
    'src/app/Controller.cpp', 'src/app/ControllerFiles.cpp', 'src/app/ControllerPlayback.cpp',
    'src/audio/ExportAudio.cpp', 'src/audio/ExportAudio.h', 'src/audio/ExportEncode.cpp',
    'src/audio/ExportRender.cpp', 'src/audio/ExportTags.cpp', 'src/audio/ExportWaveform.cpp',
    'src/audio/ExportWriter.cpp', 'src/audio/Mp3Correction.cpp', 'src/library/TrackEditor.cpp',
    'src/library/UserCollections.cpp', 'src/playback/PlaybackQueue.h',
}
NARROW_SKIP = {'{}0123456789ABCDEFabcdef-', 'fmt ', 'image/png', 'image/jpeg',
               'WAV exceeds 4 GiB. Choose FLAC.x', 'Front Cover',
               'ring capacity must be a representable power of two'}
FORMAT_UI = {'Exporting... {:.0f}%', '{} displayed bars; {} measured frequency ranges',
             '{:.0f} ms', '{} hr {} min', '{} min'}

def eligible(path, prefix, dec, kind):
    if path in SKIP_FILES: return False
    if prefix == '' and path not in NARROW_FILES: return False
    if prefix == '' and dec in NARROW_SKIP: return False
    if kind == 'UI': return True
    if kind == 'FORMAT': return dec in FORMAT_UI
    return False

def plan():
    work = {}
    for dp, _, fs in os.walk('.'):
        pass
    for root in ('app', 'src'):
        for dp, _, fs in os.walk(root):
            for f in fs:
                if not f.endswith(('.cpp', '.h')): continue
                p = os.path.join(dp, f).replace('\\', '/')
                text = open(p, newline='', encoding='utf-8', errors='replace').read()
                edits = [(s, e, kind, pre) for (_, _, s, e, pre, dec, kind) in classify(p, text)
                         if eligible(p, pre, dec, kind)]
                if edits: work[p] = (text, edits)
    return work

def apply(p, text, edits):
    for s, e, kind, pre in sorted(edits, reverse=True):
        if kind == 'FORMAT':
            m = list(re.finditer(r'std::format\(\s*$', text[:s]))
            fm = m[-1]
            text = text[:fm.start()] + 'Fmt(' + text[fm.end():]  # keeps what stood between
            s2, e2 = s - (fm.end() - fm.start()) + 4, e - (fm.end() - fm.start()) + 4
            continue
        text = text[:s] + 'Tr(' + text[s:e] + ')' + text[e:]
    return text

if __name__ == '__main__':
    work = plan()
    n = 0
    for p, (text, edits) in sorted(work.items()):
        n += len(edits)
        if '--apply' in sys.argv:
            new = apply(p, text, edits)
            if '"util/I18n.h"' not in new:
                incs = list(re.finditer(r'^#include "[^"]+"\r?\n', new, re.M))
                nl = '\r\n' if '\r\n' in new else '\n'
                if incs:
                    at = incs[-1].end()
                    new = new[:at] + '#include "util/I18n.h"' + nl + new[at:]
                else:
                    m = re.search(r'^(#pragma once\r?\n|#include <)', new, re.M)
                    at = m.start() if m else 0
                    if m and m.group(1).startswith('#pragma'): at = m.end()
                    new = new[:at] + '#include "util/I18n.h"' + nl + new[at:]
            open(p, 'w', newline='', encoding='utf-8').write(new)
        else:
            print(p, len(edits))
    print('total', n, 'files', len(work))
