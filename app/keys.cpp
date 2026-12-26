// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "keys.h"

#include "wayland-fake-input-client-protocol.h"

#include <QGuiApplication>
#include <QHash>
#include <wayland-client.h>

using namespace Qt::StringLiterals;

namespace
{
// Linux input key codes, as a remote control sends them: Back and Home are the remote's own keys,
// which Plasma Bigscreen takes as going back and going to the home screen
const QHash<QString, quint32> codes{
    {u"up"_s, 103},
    {u"down"_s, 108},
    {u"left"_s, 105},
    {u"right"_s, 106},
    {u"ok"_s, 28},
    {u"back"_s, 158},
    {u"home"_s, 172},
    {u"play_pause"_s, 164},
};

void global(void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t version)
{
    static_cast<Keys *>(data)->offered(registry, name, interface, version);
}

void globalRemove(void *, wl_registry *, uint32_t)
{
}

const wl_registry_listener registryListener{global, globalRemove};
}

Keys::Keys(QObject *parent)
    : QObject(parent)
{
}

Keys::~Keys()
{
    if (m_input) {
        wl_proxy_destroy(reinterpret_cast<wl_proxy *>(m_input));
    }
    if (m_queue) {
        wl_event_queue_destroy(m_queue);
    }
}

QStringList Keys::names()
{
    return {u"up"_s, u"down"_s, u"left"_s, u"right"_s, u"ok"_s, u"back"_s, u"home"_s, u"play_pause"_s};
}

void Keys::offered(void *registry, quint32 name, const char *interface, quint32 version)
{
    if (!m_input && qstrcmp(interface, org_kde_kwin_fake_input_interface.name) == 0 && version >= 4) {
        // Version 4 has keys; nothing later is needed
        m_input = static_cast<org_kde_kwin_fake_input *>(
            wl_registry_bind(static_cast<wl_registry *>(registry), name, &org_kde_kwin_fake_input_interface, 4));
    }
}

bool Keys::connectInput()
{
    if (m_input) {
        return true;
    }
    auto *wayland = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!wayland || !wayland->display()) {
        qWarning() << "Keys can only be pressed in a Wayland session";
        return false;
    }
    wl_display *display = wayland->display();
    // Looked up on a queue of its own, so Qt's handling of the connection isn't disturbed
    if (!m_queue) {
        m_queue = wl_display_create_queue(display);
    }
    auto *wrapped = static_cast<wl_display *>(wl_proxy_create_wrapper(display));
    wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(wrapped), m_queue);
    wl_registry *registry = wl_display_get_registry(wrapped);
    wl_proxy_wrapper_destroy(wrapped);
    wl_registry_add_listener(registry, &registryListener, this);
    wl_display_roundtrip_queue(display, m_queue);
    wl_registry_destroy(registry);
    if (!m_input) {
        qWarning() << "The compositor doesn't let this program press keys";
        return false;
    }
    org_kde_kwin_fake_input_authenticate(m_input, "PlankSecurity", "Remote control from Home Assistant");
    wl_display_flush(display);
    return true;
}

bool Keys::press(const QString &name)
{
    const auto code = codes.constFind(name);
    if (code == codes.constEnd() || !connectInput()) {
        return false;
    }
    org_kde_kwin_fake_input_keyboard_key(m_input, *code, WL_KEYBOARD_KEY_STATE_PRESSED);
    org_kde_kwin_fake_input_keyboard_key(m_input, *code, WL_KEYBOARD_KEY_STATE_RELEASED);
    wl_display_flush(qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>()->display());
    return true;
}
