#include "write/proc.h"

#include <QProcess>
#include <csignal>
#include <unistd.h>

namespace hxdl::write {

QProcessEnvironment cleanEnv() {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    const QString appdir = env.value(QStringLiteral("APPDIR"));
    if (!appdir.isEmpty()) {
        QStringList keep;
        for (const QString &d : env.value(QStringLiteral("LD_LIBRARY_PATH")).split(u':', Qt::SkipEmptyParts))
            if (!d.startsWith(appdir))
                keep << d;
        if (keep.isEmpty())
            env.remove(QStringLiteral("LD_LIBRARY_PATH"));
        else
            env.insert(QStringLiteral("LD_LIBRARY_PATH"), keep.join(u':'));
        for (const char *k : {"QT_PLUGIN_PATH", "QML_IMPORT_PATH", "QML2_IMPORT_PATH", "QT_MEDIA_BACKEND",
                              "QTWEBENGINEPROCESS_PATH", "QTWEBENGINE_RESOURCES_PATH", "QTWEBENGINE_LOCALES_PATH"})
            env.remove(QString::fromLatin1(k));
    }
    env.insert(QStringLiteral("GIT_TERMINAL_PROMPT"), QStringLiteral("0"));
    env.insert(QStringLiteral("GH_PROMPT_DISABLED"), QStringLiteral("1"));
    env.insert(QStringLiteral("NO_COLOR"), QStringLiteral("1"));
    return env;
}

void startInGroup(QProcess *p, const QString &program, const QStringList &args) {
    p->setProcessEnvironment(cleanEnv());
    p->setChildProcessModifier([] { ::setpgid(0, 0); });
    p->start(program, args);
}

void stopGroup(QProcess *p) {
    if (p->state() == QProcess::NotRunning)
        return;
    const qint64 pid = p->processId();
    if (pid > 0)
        ::kill(-pid_t(pid), SIGTERM);
    if (!p->waitForFinished(3000) && pid > 0) {
        ::kill(-pid_t(pid), SIGKILL);
        p->waitForFinished(1000);
    }
}

} // namespace hxdl::write
