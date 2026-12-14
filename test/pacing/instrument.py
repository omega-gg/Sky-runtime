# Adds a timing log to WDeclarativePlayer.cpp, for the pacing test only (never committed).
# SK_PACE_LOG=<file> writes 'S <ns>' at each window swap and 'U <ns> <mHz>' at each new frame
# the item takes, with the screen refresh rate in millihertz.
#     python instrument.py <WDeclarativePlayer.cpp>
import sys

path = sys.argv[1]
s = open(path, newline='').read()
nl = '\r\n' if '\r\n' in s else '\n'
s = s.replace('\r\n', '\n')

assert 'paceLog' not in s, 'already instrumented'

head = '''#include "WDeclarativePlayer.h"

// PACE: timing log of the pacing test.
#include <cstdio>
#include <QDeadlineTimer>
#include <QQuickWindow>
#include <QScreen>

static void paceLog(char tag, qint64 value)
{
    static FILE * file = NULL;
    static bool   done = false;

    if (done == false)
    {
        done = true;

        QByteArray path = qgetenv("SK_PACE_LOG");

        if (path.isEmpty() == false)
        {
            file = fopen(path.constData(), "w");

            if (file) setvbuf(file, NULL, _IOFBF, 1 << 22);
        }
    }

    if (file == NULL) return;

    fprintf(file, "%c %lld %lld\\n", tag,
            QDeadlineTimer::current(Qt::PreciseTimer).deadlineNSecs(), value);
}
'''

def rep(old, new, count=1):
    global s
    assert s.count(old) == count, (old, s.count(old))
    s = s.replace(old, new)

rep('#include "WDeclarativePlayer.h"\n', head)

rep('void WDeclarativePlayerPrivate::onSwapped()\n{\n',
    'void WDeclarativePlayerPrivate::onSwapped()\n{\n    paceLog(\'S\', 0);\n\n')

frame = '''        d->frame.state = WAbstractBackend::FrameDefault;

        {
            QQuickWindow * view = window();

            paceLog('U', (view && view->screen()) ? qint64(view->screen()->refreshRate() * 1000)
                                                  : 0);
        }
'''

for state in ('FrameReset', 'FrameUpdate'):
    rep('    else if (state == WAbstractBackend::%s)\n    {\n'
        '        d->frame.state = WAbstractBackend::FrameDefault;\n' % state,
        '    else if (state == WAbstractBackend::%s)\n    {\n' % state + frame)

open(path, 'w', newline='').write(s.replace('\n', nl))
print('instrumented', path)
