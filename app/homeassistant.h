// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <QDateTime>
#include <QFileSystemWatcher>
#include <QHash>
#include <QJSValue>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QWebSocket>

#include <functional>

// The connection to Home Assistant.
//
// Signing in works like Home Assistant's own apps: a user name and password (and a code, with
// two-step sign-in) give a refresh token, kept in ~/.config/planksecurity/account.json, readable
// only by the user; short-lived access tokens come from it as needed. A long-lived access token
// made in Home Assistant works too.
//
// While entities are watched, a WebSocket stays open, so a ring arrives at once, with nothing on this
// computer for Home Assistant to reach. It reconnects after the network drops or the computer wakes.
class HomeAssistant : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // The server's address, such as http://192.168.1.10:8123
    Q_PROPERTY(QString address READ address NOTIFY accountChanged)
    Q_PROPERTY(bool signedIn READ signedIn NOTIFY accountChanged)
    // Whether the live connection is open, for watching entities
    Q_PROPERTY(bool connected READ connected NOTIFY connectedChanged)
    // Why the live connection isn't open, or ""
    Q_PROPERTY(QString problem READ problem NOTIFY connectedChanged)

public:
    explicit HomeAssistant(QObject *parent = nullptr);

    QString address() const;
    bool signedIn() const;
    bool connected() const;
    QString problem() const;

    // An address as typed, made whole: http:// when no scheme is given, and port 8123 when neither is
    Q_INVOKABLE static QString normalizeAddress(const QString &typed);

    // Signs in; callback(error, needsCode): with two-step sign-in, needsCode is true and submitCode() goes on
    Q_INVOKABLE void signIn(const QString &address, const QString &userName, const QString &password, const QJSValue &callback);
    Q_INVOKABLE void submitCode(const QString &code, const QJSValue &callback);
    // Uses a long-lived access token; callback(error)
    Q_INVOKABLE void useToken(const QString &address, const QString &token, const QJSValue &callback);
    // Forgets the account, and tells Home Assistant to drop its refresh token
    Q_INVOKABLE void signOut();

    // Entities of the given domains, such as ["camera"]: callback(error, [{ id, name, state }]) by name
    Q_INVOKABLE void entities(const QStringList &domains, const QJSValue &callback);
    // A stream of a camera, through Home Assistant: callback(error, url). Needs the live connection.
    Q_INVOKABLE void cameraStream(const QString &entityId, const QJSValue &callback);

    // Calls a Home Assistant action, such as media_player.turn_off with { entity_id }: callback(error)
    Q_INVOKABLE void callService(const QString &domain, const QString &service, const QVariantMap &data, const QJSValue &callback = QJSValue());
    // A watched entity's state as last reported, or "" when not known
    Q_INVOKABLE QString stateOf(const QString &entityId) const;
    // A media player's device: callback(error, mac, remote), its network address for Wake-on-LAN and
    // the remote entity that sends its keys, either "" when it has none. Needs the live connection.
    Q_INVOKABLE void deviceDetails(const QString &entityId, const QJSValue &callback);

    // Keeps the live connection open for these entities, reporting their changes; none closes it
    Q_INVOKABLE void watch(const QStringList &entityIds);
    // Makes a Button helper in Home Assistant (needs an administrator's account and the live connection);
    // the callback gets an error, or "" and the new helper's entity id
    Q_INVOKABLE void createButton(const QString &name, const QString &icon, const QJSValue &callback);
    // Makes a Text helper the same way, holding up to 255 characters; the callback gets the error and its entity id
    Q_INVOKABLE void createText(const QString &name, const QString &icon, const QJSValue &callback);

Q_SIGNALS:
    void accountChanged();
    void connectedChanged();
    // An entity changed state while watched
    void entityChanged(const QString &entityId, const QString &state, const QString &previous);
    // A watched entity as it is when watching starts, with when its state last changed (seconds since 1970)
    void entityLoaded(const QString &entityId, const QString &state, double lastChanged);

private:
    using Reply = std::function<void(const QString &error, const QJsonObject &result)>;
    using RawReply = std::function<void(const QString &error, const QJsonValue &result)>;

    void loadAccount();
    void saveAccount();
    void watchAccountFile();

    // Runs then(error) with a valid access token in m_accessToken, refreshing it first when needed
    void withToken(const std::function<void(const QString &error)> &then);
    void postForm(const QString &address, const QString &path, const QList<std::pair<QString, QString>> &fields, const Reply &reply);
    void postJson(const QString &address, const QString &path, const QJsonObject &body, const Reply &reply);
    void finishFlow(const QJsonObject &result, const QJSValue &callback);

    void openSocket();
    void closeSocket();
    void onSocketMessage(const QString &text);
    void sendMessage(QJsonObject message, const Reply &reply = {});
    void sendRaw(QJsonObject message, const RawReply &reply);
    void setConnected(bool connected, const QString &problem = {});

    static void call(const QJSValue &callback, const QJSValueList &arguments);

    QNetworkAccessManager m_network;
    QFileSystemWatcher m_accountWatcher;

    QString m_address;
    QString m_refreshToken;
    // A long-lived token, used as it is
    QString m_longLivedToken;
    QString m_accessToken;
    QDateTime m_accessExpires;

    // A sign-in in progress
    QString m_flowAddress;
    QString m_flowId;

    QWebSocket m_socket;
    QStringList m_watched;
    QHash<QString, QString> m_states;
    QHash<int, Reply> m_pending;
    QHash<int, RawReply> m_pendingRaw;
    int m_nextId = 1;
    int m_subscriptionId = 0;
    bool m_connected = false;
    QString m_problem;
    bool m_retriedAuth = false;
    QTimer m_reconnect;
    QTimer m_heartbeat;
    QDateTime m_lastMessage;
};
