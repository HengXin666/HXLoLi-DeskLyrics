#include "mpris/adaptors.h"

#include "mpris/mpris.h"

#include <QGuiApplication>

namespace hxdl {

MprisRootAdaptor::MprisRootAdaptor(Mpris *m) : QDBusAbstractAdaptor(m), m_(m) {}

QString MprisRootAdaptor::identity() const {
    return QGuiApplication::applicationDisplayName();
}

QString MprisRootAdaptor::desktopEntry() const {
    return QGuiApplication::desktopFileName();
}

void MprisRootAdaptor::Raise() {
    m_->raise();
}

void MprisRootAdaptor::Quit() {
    m_->quit();
}

MprisPlayerAdaptor::MprisPlayerAdaptor(Mpris *m) : QDBusAbstractAdaptor(m), m_(m) {
    connect(m, &Mpris::seeked, this, &MprisPlayerAdaptor::Seeked);
}

QString MprisPlayerAdaptor::playbackStatus() const {
    return m_->playbackStatus();
}

QVariantMap MprisPlayerAdaptor::metadata() const {
    return m_->metadata();
}

double MprisPlayerAdaptor::volume() const {
    return m_->volume();
}

void MprisPlayerAdaptor::setVolume(double v) {
    m_->setVolume(v);
}

qlonglong MprisPlayerAdaptor::position() const {
    return m_->positionUs();
}

bool MprisPlayerAdaptor::canGoNext() const {
    return m_->canGoNext();
}

bool MprisPlayerAdaptor::canPlay() const {
    return m_->canPlay();
}

bool MprisPlayerAdaptor::canPause() const {
    return m_->canPause();
}

bool MprisPlayerAdaptor::canSeek() const {
    return m_->canSeek();
}

void MprisPlayerAdaptor::Next() {
    m_->next();
}

void MprisPlayerAdaptor::Previous() {
    m_->previous();
}

void MprisPlayerAdaptor::Pause() {
    m_->pause();
}

void MprisPlayerAdaptor::PlayPause() {
    m_->playPause();
}

void MprisPlayerAdaptor::Stop() {
    m_->stop();
}

void MprisPlayerAdaptor::Play() {
    m_->play();
}

void MprisPlayerAdaptor::Seek(qlonglong offset) {
    m_->seekBy(offset);
}

void MprisPlayerAdaptor::SetPosition(const QDBusObjectPath &trackId, qlonglong position) {
    m_->setPosition(trackId, position);
}

} // namespace hxdl
