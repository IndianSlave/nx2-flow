# SPDX-License-Identifier: GPL-2.0-or-later
"""source/web_site.h from web/: the web manager's page (index.html, app.js, app.css), built into the menu.

    python tools/embed_web.py           (regenerate source/web_site.h)
    python tools/embed_web.py --check   (verify source/web_site.h matches web/)
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
WEB = os.path.join(HERE, '..', 'web')
OUT = os.path.join(HERE, '..', 'source', 'web_site.h')
# (what is served, at which path, as what)
FILES = [('/', 'index.html', 'text/html; charset=utf-8'),
         ('/app.js', 'app.js', 'text/javascript; charset=utf-8'),
         ('/app.css', 'app.css', 'text/css; charset=utf-8')]


def raw(text):
    tag = 'NX2WEB'
    assert ')' + tag + '"' not in text
    # (a raw string has a most length in some compilers: cut in pieces the compiler joins)
    pieces = [text[k:k + 8000] for k in range(0, len(text), 8000)] or ['']
    return '\n'.join('R"' + tag + '(' + p + ')' + tag + '"' for p in pieces)


def build():
    out = ['// SPDX-License-Identifier: GPL-2.0-or-later',
           '// Made by tools/embed_web.py from web/: not to be edited.',
           '#pragma once', '', '#include <cstddef>', '', 'namespace Web {',
           'struct SiteFile {', '    const char* path;', '    const char* type;', '    const char* data;', '    std::size_t size;', '};',
           'inline constexpr SiteFile kSiteFiles[] = {']
    for path, name, kind in FILES:
        with open(os.path.join(WEB, name), encoding='utf-8') as f:
            text = f.read()
        data = text.encode('utf-8')
        out.append('    {"%s", "%s",\n%s,\n     %d},' % (path, kind, raw(text), len(data)))
    out += ['};', '} // namespace Web', '']
    return '\n'.join(out)


def main():
    text = build()
    if '--check' in sys.argv:
        with open(OUT, encoding='utf-8') as f:
            same = f.read() == text
        print('web_site.h matches web/' if same else 'web_site.h is out of date: run tools/embed_web.py')
        return 0 if same else 1
    with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    return 0


if __name__ == '__main__':
    sys.exit(main())
