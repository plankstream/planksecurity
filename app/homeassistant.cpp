// SPDX-FileCopyrightText: 2026 PlankSecurity contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "homeassistant.h"

#include <KLocalizedString>

#include <QCollator>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>
#include <QUrlQuery>

using namespace Qt::StringLiterals;

namespace
{
// Home Assistant knows apps by an address; it doesn't need to exist, as the redirect is on the same host
const QString ClientId = u"https://plankstream.github.io/planksecurity/"_s;
const QString RedirectUri = u"https://plankstream.github.io/planksecurity/signed-in"_s;

QString accountPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/planksecurity/account.json"_s;
}

QString networkError(QNetworkReply *reply)
{
    if (reply->error() == QNetworkReply::ConnectionRefusedError || reply->error() == QNetworkReply::HostNotFoundError
        || reply->error() == QNetworkReply::TimeoutError || reply->error() == QNetworkReply::OperationCanceledError) {
        return i18n("Home Assistant can't be reached at that address.");
    }
    if (reply->error() == QNetworkReply::SslHandshakeFailedError) {
        return i18n("Home Assistant's certificate isn't trusted by this computer.");
    }
    return reply->errorString();
}
}

HomeAssistant::HomeAssistant(QObject *parent)
    : QObject(parent)
{
    loadAccount();
    connect(&m_accountWatcher, &QFileSystemWatcher::fileChanged, this, [this] {
        watchAccountFile();
        const QString address = m_address;
        const QString refresh = m_refreshToken;
        const QString longLived = m_longLivedToken;
        loadAccount();
        if (address != m_address || refresh != m_refreshToken || longLived != m_longLivedToken) {
            m_accessToken.clear();
            Q_EMIT accountChanged();
            closeSocket();
            openSocket();
        }
    });
    connect(&m_accountWatcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        if (QFileInfo::exists(accountPath()) && m_accountWatcher.files().isEmpty()) {
            watchAccountFile();
            loadAccount();
            m_accessToken.clear();
            Q_EMIT accountChanged();
            closeSocket();
            openSocket();
        }
    });
    watchAccountFile();

    // Tries again after a while, longer each time, up to a minute
    m_reconnect.setSingleShot(true);
    connect(&m_reconnect, &QTimer::timeout, this, &HomeAssistant::openSocket);

    // A connection can die without a word, such as when the computer sleeps, so check it's alive
    m_heartbeat.setInterval(30000);
    connect(&m_heartbeat, &QTimer::timeout, this, [this] {
        if (m_lastMessage.isValid() && m_lastMessage.secsTo(QDateTime::currentDateTimeUtc()) > 70) {
            m_socket.abort();
            return;
        }
        sendMessage({{u"type"_s, u"ping"_s}});
    });

    connect(&m_socket, &QWebSocket::textMessageReceived, this, &HomeAssistant::onSocketMessage);
    connect(&m_socket, &QWebSocket::disconnected, this, [this] {
        m_heartbeat.stop();
        const auto pending = std::exchange(m_pending, {});
        for (const Reply &reply : pending) {
            reply(i18n("The connection to Home Assistant closed."), {});
        }
        const auto pendingRaw = std::exchange(m_pendingRaw, {});
        for (const RawReply &reply : pendingRaw) {
            reply(i18n("The connection to Home Assistant closed."), {});
        }
        const bool wanted = !m_watched.isEmpty() && signedIn();
        setConnected(false, wanted ? (m_problem.isEmpty() ? i18n("Can't reach Home Assistant; trying again.") : m_problem) : QString());
        if (wanted && !m_reconnect.isActive()) {
            m_reconnect.setInterval(qMin(qMax(5000, m_reconnect.interval() * 2), 60000));
            m_reconnect.start();
        }
    });
}

QString HomeAssistant::address() const
{
    return m_address;
}

bool HomeAssistant::signedIn() const
{
    return !m_address.isEmpty() && (!m_refreshToken.isEmpty() || !m_longLivedToken.isEmpty());
}

bool HomeAssistant::connected() const
{
    return m_connected;
}

QString HomeAssistant::problem() const
{
    return m_problem;
}

QString HomeAssistant::normalizeAddress(const QString &typed)
{
    QString text = typed.trimmed();
    while (text.endsWith(u'/')) {
        text.chop(1);
    }
    if (text.isEmpty()) {
        return text;
    }
    const bool hasScheme = text.contains(u"://"_s);
    if (!hasScheme) {
        // A port typed after the host, or an IPv6 address in brackets with one
        static const QRegularExpression withPort(u"^(\\[[^\\]]*\\]|[^:/]+):\\d+"_s);
        text = u"http://"_s + text + (withPort.match(text).hasMatch() ? QString() : u":8123"_s);
    }
    return text;
}

void HomeAssistant::loadAccount()
{
    m_address.clear();
    m_refreshToken.clear();
    m_longLivedToken.clear();
    QFile file(accountPath());
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonObject account = QJsonDocument::fromJson(file.readAll()).object();
    m_address = account.value("address"_L1).toString();
    m_refreshToken = account.value("refreshToken"_L1).toString();
    m_longLivedToken = account.value("longLivedToken"_L1).toString();
}

void HomeAssistant::saveAccount()
{
    const QString path = accountPath();
    if (!signedIn()) {
        QFile::remove(path);
        return;
    }
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    // Only the user can read it; set before anything is written
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return;
    }
    file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    QJsonObject account{{u"address"_s, m_address}};
    if (!m_refreshToken.isEmpty()) {
        account.insert(u"refreshToken"_s, m_refreshToken);
    }
    if (!m_longLivedToken.isEmpty()) {
        account.insert(u"longLivedToken"_s, m_longLivedToken);
    }
    file.write(QJsonDocument(account).toJson());
    file.close();
    watchAccountFile();
}

void HomeAssistant::watchAccountFile()
{
    const QString path = accountPath();
    const QString folder = QFileInfo(path).path();
    QDir().mkpath(folder);
    if (QFileInfo::exists(path) && !m_accountWatcher.files().contains(path)) {
        m_accountWatcher.addPath(path);
    }
    if (!m_accountWatcher.directories().contains(folder)) {
        m_accountWatcher.addPath(folder);
    }
}

void HomeAssistant::call(const QJSValue &callback, const QJSValueList &arguments)
{
    if (callback.isCallable()) {
        QJSValue(callback).call(arguments);
    }
}

void HomeAssistant::postForm(const QString &address, const QString &path, const QList<std::pair<QString, QString>> &fields, const Reply &reply)
{
    QUrlQuery query;
    for (const auto &[key, value] : fields) {
        query.addQueryItem(key, QString::fromUtf8(QUrl::toPercentEncoding(value)));
    }
    QNetworkRequest request(QUrl(address + path));
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/x-www-form-urlencoded"_s);
    request.setTransferTimeout(15000);
    QNetworkReply *networkReply = m_network.post(request, query.toString(QUrl::FullyEncoded).toUtf8());
    connect(networkReply, &QNetworkReply::finished, this, [networkReply, reply] {
        networkReply->deleteLater();
        const QJsonObject result = QJsonDocument::fromJson(networkReply->readAll()).object();
        const int status = networkReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 0) {
            reply(networkError(networkReply), {});
        } else if (status >= 400) {
            reply(result.value("error_description"_L1).toString(result.value("error"_L1).toString(networkReply->errorString())), result);
        } else {
            reply({}, result);
        }
    });
}

void HomeAssistant::postJson(const QString &address, const QString &path, const QJsonObject &body, const Reply &reply)
{
    QNetworkRequest request(QUrl(address + path));
    request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_s);
    request.setTransferTimeout(15000);
    QNetworkReply *networkReply = m_network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(networkReply, &QNetworkReply::finished, this, [networkReply, reply] {
        networkReply->deleteLater();
        const QJsonObject result = QJsonDocument::fromJson(networkReply->readAll()).object();
        const int status = networkReply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 0) {
            reply(networkError(networkReply), {});
        } else if (status >= 400) {
            reply(result.value("message"_L1).toString(networkReply->errorString()), result);
        } else {
            reply({}, result);
        }
    });
}

void HomeAssistant::signIn(const QString &address, const QString &userName, const QString &password, const QJSValue &callback)
{
    const QString server = normalizeAddress(address);
    if (QUrl(server).host().isEmpty()) {
        call(callback, {i18n("Type Home Assistant's address."), false});
        return;
    }
    const QJsonObject start{
        {u"client_id"_s, ClientId},
        {u"handler"_s, QJsonArray{u"homeassistant"_s, QJsonValue()}},
        {u"redirect_uri"_s, RedirectUri},
    };
    postJson(server, u"/auth/login_flow"_s, start, [this, server, userName, password, callback](const QString &error, const QJsonObject &flow) {
        if (!error.isEmpty() || flow.value("flow_id"_L1).toString().isEmpty()) {
            call(callback, {error.isEmpty() ? i18n("That doesn't look like Home Assistant.") : error, false});
            return;
        }
        m_flowAddress = server;
        m_flowId = flow.value("flow_id"_L1).toString();
        const QJsonObject credentials{{u"client_id"_s, ClientId}, {u"username"_s, userName}, {u"password"_s, password}};
        postJson(server, u"/auth/login_flow/"_s + m_flowId, credentials, [this, callback](const QString &error, const QJsonObject &result) {
            if (!error.isEmpty()) {
                call(callback, {error, false});
                return;
            }
            finishFlow(result, callback);
        });
    });
}

void HomeAssistant::submitCode(const QString &code, const QJSValue &callback)
{
    if (m_flowId.isEmpty()) {
        call(callback, {i18n("Sign in again."), false});
        return;
    }
    const QJsonObject body{{u"client_id"_s, ClientId}, {u"code"_s, code.trimmed()}};
    postJson(m_flowAddress, u"/auth/login_flow/"_s + m_flowId, body, [this, callback](const QString &error, const QJsonObject &result) {
        if (!error.isEmpty()) {
            call(callback, {error, false});
            return;
        }
        finishFlow(result, callback);
    });
}

// A step of signing in has answered: another form (a wrong password, or a code to type), or a code for tokens
void HomeAssistant::finishFlow(const QJsonObject &result, const QJSValue &callback)
{
    const QString type = result.value("type"_L1).toString();
    if (type == "form"_L1) {
        const QString base = result.value("errors"_L1).toObject().value("base"_L1).toString();
        const bool needsCode = result.value("step_id"_L1).toString() == "mfa"_L1;
        QString error;
        if (base == "invalid_auth"_L1) {
            error = i18n("The user name or password isn't right.");
        } else if (base == "invalid_code"_L1) {
            error = i18n("That code isn't right.");
        } else if (!base.isEmpty()) {
            error = base;
        }
        call(callback, {error, needsCode});
        return;
    }
    if (type != "create_entry"_L1) {
        m_flowId.clear();
        call(callback, {i18n("Signing in was stopped (%1). Try again.", result.value("reason"_L1).toString(type)), false});
        return;
    }
    const QString code = result.value("result"_L1).toString();
    const QString server = m_flowAddress;
    m_flowId.clear();
    postForm(server, u"/auth/token"_s, {{u"grant_type"_s, u"authorization_code"_s}, {u"code"_s, code}, {u"client_id"_s, ClientId}},
             [this, server, callback](const QString &error, const QJsonObject &tokens) {
                 if (!error.isEmpty() || tokens.value("refresh_token"_L1).toString().isEmpty()) {
                     call(callback, {error.isEmpty() ? i18n("Home Assistant didn't give a token.") : error, false});
                     return;
                 }
                 m_address = server;
                 m_refreshToken = tokens.value("refresh_token"_L1).toString();
                 m_longLivedToken.clear();
                 m_accessToken = tokens.value("access_token"_L1).toString();
                 m_accessExpires = QDateTime::currentDateTimeUtc().addSecs(tokens.value("expires_in"_L1).toInt(1800) - 60);
                 saveAccount();
                 Q_EMIT accountChanged();
                 closeSocket();
                 openSocket();
                 call(callback, {QString(), false});
             });
}

void HomeAssistant::useToken(const QString &address, const QString &token, const QJSValue &callback)
{
    const QString server = normalizeAddress(address);
    const QString trimmed = token.trimmed();
    QNetworkRequest request(QUrl(server + u"/api/"_s));
    request.setRawHeader("Authorization", "Bearer " + trimmed.toUtf8());
    request.setTransferTimeout(15000);
    QNetworkReply *reply = m_network.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, server, trimmed, callback] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 0) {
            call(callback, {networkError(reply)});
            return;
        }
        if (status != 200) {
            call(callback, {status == 401 ? i18n("Home Assistant didn't accept that token.") : reply->errorString()});
            return;
        }
        m_address = server;
        m_longLivedToken = trimmed;
        m_refreshToken.clear();
        m_accessToken.clear();
        saveAccount();
        Q_EMIT accountChanged();
        closeSocket();
        openSocket();
        call(callback, {QString()});
    });
}

void HomeAssistant::signOut()
{
    if (!m_refreshToken.isEmpty()) {
        postForm(m_address, u"/auth/token"_s, {{u"action"_s, u"revoke"_s}, {u"token"_s, m_refreshToken}}, [](const QString &, const QJsonObject &) { });
    }
    m_address.clear();
    m_refreshToken.clear();
    m_longLivedToken.clear();
    m_accessToken.clear();
    saveAccount();
    Q_EMIT accountChanged();
    closeSocket();
}

void HomeAssistant::withToken(const std::function<void(const QString &error)> &then)
{
    if (!signedIn()) {
        then(i18n("Not signed in to Home Assistant."));
        return;
    }
    if (!m_longLivedToken.isEmpty()) {
        m_accessToken = m_longLivedToken;
        then({});
        return;
    }
    if (!m_accessToken.isEmpty() && QDateTime::currentDateTimeUtc() < m_accessExpires) {
        then({});
        return;
    }
    postForm(m_address, u"/auth/token"_s, {{u"grant_type"_s, u"refresh_token"_s}, {u"refresh_token"_s, m_refreshToken}, {u"client_id"_s, ClientId}},
             [this, then](const QString &error, const QJsonObject &tokens) {
                 if (!error.isEmpty()) {
                     // A refused refresh token was signed out in Home Assistant
                     then(tokens.value("error"_L1).toString() == "invalid_grant"_L1 ? i18n("Home Assistant signed this TV out. Sign in again.") : error);
                     return;
                 }
                 m_accessToken = tokens.value("access_token"_L1).toString();
                 m_accessExpires = QDateTime::currentDateTimeUtc().addSecs(tokens.value("expires_in"_L1).toInt(1800) - 60);
                 then({});
             });
}

void HomeAssistant::entities(const QStringList &domains, const QJSValue &callback)
{
    withToken([this, domains, callback](const QString &error) {
        if (!error.isEmpty()) {
            call(callback, {error, QJSValue()});
            return;
        }
        QNetworkRequest request(QUrl(m_address + u"/api/states"_s));
        request.setRawHeader("Authorization", "Bearer " + m_accessToken.toUtf8());
        request.setTransferTimeout(20000);
        QNetworkReply *reply = m_network.get(request);
        connect(reply, &QNetworkReply::finished, this, [this, reply, domains, callback] {
            reply->deleteLater();
            if (reply->error() != QNetworkReply::NoError) {
                call(callback, {networkError(reply), QJSValue()});
                return;
            }
            QVariantList found;
            for (const QJsonValue &value : QJsonDocument::fromJson(reply->readAll()).array()) {
                const QJsonObject state = value.toObject();
                const QString id = state.value("entity_id"_L1).toString();
                if (!domains.contains(id.section(u'.', 0, 0))) {
                    continue;
                }
                const QString name = state.value("attributes"_L1).toObject().value("friendly_name"_L1).toString(id);
                found.append(QVariantMap{{u"id"_s, id}, {u"name"_s, name}, {u"state"_s, state.value("state"_L1).toString()}});
            }
            QCollator collator;
            collator.setNumericMode(true);
            std::sort(found.begin(), found.end(), [&collator](const QVariant &a, const QVariant &b) {
                return collator.compare(a.toMap().value(u"name"_s).toString(), b.toMap().value(u"name"_s).toString()) < 0;
            });
            QJSEngine *engine = qjsEngine(this);
            call(callback, {QString(), engine ? engine->toScriptValue(found) : QJSValue()});
        });
    });
}

void HomeAssistant::cameraStream(const QString &entityId, const QJSValue &callback)
{
    if (!m_connected) {
        call(callback, {m_problem.isEmpty() ? i18n("Not connected to Home Assistant.") : m_problem, QString()});
        return;
    }
    sendMessage({{u"type"_s, u"camera/stream"_s}, {u"entity_id"_s, entityId}}, [this, callback](const QString &error, const QJsonObject &result) {
        const QString url = result.value("url"_L1).toString();
        if (!error.isEmpty() || url.isEmpty()) {
            call(callback, {error.isEmpty() ? i18n("Home Assistant has no stream for that camera.") : error, QString()});
            return;
        }
        call(callback, {QString(), url.startsWith(u'/') ? m_address + url : url});
    });
}

void HomeAssistant::callService(const QString &domain, const QString &service, const QVariantMap &data, const QJSValue &callback)
{
    withToken([this, domain, service, data, callback](const QString &error) {
        if (!error.isEmpty()) {
            call(callback, {error});
            return;
        }
        QNetworkRequest request(QUrl(m_address + u"/api/services/"_s + domain + u'/' + service));
        request.setRawHeader("Authorization", "Bearer " + m_accessToken.toUtf8());
        request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/json"_s);
        request.setTransferTimeout(15000);
        QNetworkReply *reply = m_network.post(request, QJsonDocument(QJsonObject::fromVariantMap(data)).toJson(QJsonDocument::Compact));
        connect(reply, &QNetworkReply::finished, this, [this, reply, callback] {
            reply->deleteLater();
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (status == 0) {
                call(callback, {networkError(reply)});
            } else if (status >= 400) {
                const QString message = QJsonDocument::fromJson(reply->readAll()).object().value("message"_L1).toString();
                call(callback, {message.isEmpty() ? reply->errorString() : message});
            } else {
                call(callback, {QString()});
            }
        });
    });
}

QString HomeAssistant::stateOf(const QString &entityId) const
{
    return m_states.value(entityId);
}

void HomeAssistant::deviceDetails(const QString &entityId, const QJSValue &callback)
{
    if (!m_connected) {
        call(callback, {m_problem.isEmpty() ? i18n("Not connected to Home Assistant.") : m_problem, QString(), QString()});
        return;
    }
    sendMessage({{u"type"_s, u"config/entity_registry/get"_s}, {u"entity_id"_s, entityId}}, [this, callback](const QString &error, const QJsonObject &entity) {
        const QString deviceId = entity.value("device_id"_L1).toString();
        if (!error.isEmpty() || deviceId.isEmpty()) {
            call(callback, {error.isEmpty() ? i18n("Home Assistant has no device for that TV.") : error, QString(), QString()});
            return;
        }
        // The list commands answer with an array, which a reply here doesn't carry, so they're read raw
        sendRaw({{u"type"_s, u"config/device_registry/list"_s}}, [this, callback, deviceId](const QString &error, const QJsonValue &devices) {
            QString mac;
            for (const QJsonValue &value : devices.toArray()) {
                const QJsonObject device = value.toObject();
                if (device.value("id"_L1).toString() != deviceId) {
                    continue;
                }
                for (const QJsonValue &connection : device.value("connections"_L1).toArray()) {
                    const QJsonArray pair = connection.toArray();
                    if (pair.size() == 2 && pair.at(0).toString() == "mac"_L1) {
                        mac = pair.at(1).toString();
                    }
                }
            }
            if (!error.isEmpty()) {
                call(callback, {error, QString(), QString()});
                return;
            }
            sendRaw({{u"type"_s, u"config/entity_registry/list_for_display"_s}}, [callback, deviceId, mac](const QString &error, const QJsonValue &result) {
                QString remote;
                for (const QJsonValue &value : result.toObject().value("entities"_L1).toArray()) {
                    const QJsonObject entity = value.toObject();
                    const QString id = entity.value("ei"_L1).toString();
                    if (entity.value("di"_L1).toString() == deviceId && id.startsWith("remote."_L1)) {
                        remote = id;
                    }
                }
                call(callback, {error, mac, remote});
            });
        });
    });
}

void HomeAssistant::watch(const QStringList &entityIds)
{
    QStringList ids = entityIds;
    ids.removeAll(QString());
    ids.removeDuplicates();
    if (ids == m_watched) {
        return;
    }
    m_watched = ids;
    closeSocket();
    openSocket();
}

void HomeAssistant::createButton(const QString &name, const QString &icon, const QJSValue &callback)
{
    if (!m_connected) {
        call(callback, {m_problem.isEmpty() ? i18n("Not connected to Home Assistant.") : m_problem, QString()});
        return;
    }
    sendMessage({{u"type"_s, u"input_button/create"_s}, {u"name"_s, name}, {u"icon"_s, icon}}, [callback](const QString &error, const QJsonObject &result) {
        const QString id = result.value("id"_L1).toString();
        call(callback, {error, id.isEmpty() ? QString() : u"input_button."_s + id});
    });
}

void HomeAssistant::createText(const QString &name, const QString &icon, const QJSValue &callback)
{
    if (!m_connected) {
        call(callback, {m_problem.isEmpty() ? i18n("Not connected to Home Assistant.") : m_problem, QString()});
        return;
    }
    sendMessage({{u"type"_s, u"input_text/create"_s}, {u"name"_s, name}, {u"icon"_s, icon}, {u"max"_s, 255}},
                [callback](const QString &error, const QJsonObject &result) {
                    const QString id = result.value("id"_L1).toString();
                    call(callback, {error, id.isEmpty() ? QString() : u"input_text."_s + id});
                });
}

void HomeAssistant::openSocket()
{
    if (m_watched.isEmpty() || !signedIn() || m_socket.state() != QAbstractSocket::UnconnectedState) {
        return;
    }
    withToken([this](const QString &error) {
        if (!error.isEmpty()) {
            setConnected(false, error);
            if (!m_reconnect.isActive()) {
                m_reconnect.setInterval(60000);
                m_reconnect.start();
            }
            return;
        }
        QUrl url(m_address + u"/api/websocket"_s);
        url.setScheme(url.scheme() == "https"_L1 ? u"wss"_s : u"ws"_s);
        m_retriedAuth = false;
        m_problem.clear();
        m_socket.open(url);
    });
}

void HomeAssistant::closeSocket()
{
    m_reconnect.stop();
    m_reconnect.setInterval(0);
    m_states.clear();
    m_subscriptionId = 0;
    if (m_socket.state() != QAbstractSocket::UnconnectedState) {
        m_socket.abort();
    }
    setConnected(false);
}

void HomeAssistant::setConnected(bool connected, const QString &problem)
{
    if (m_connected == connected && m_problem == problem) {
        return;
    }
    m_connected = connected;
    m_problem = problem;
    Q_EMIT connectedChanged();
}

void HomeAssistant::sendMessage(QJsonObject message, const Reply &reply)
{
    if (m_socket.state() != QAbstractSocket::ConnectedState) {
        if (reply) {
            reply(i18n("Not connected to Home Assistant."), {});
        }
        return;
    }
    const int id = m_nextId++;
    message.insert(u"id"_s, id);
    if (reply) {
        m_pending.insert(id, reply);
    }
    m_socket.sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void HomeAssistant::sendRaw(QJsonObject message, const RawReply &reply)
{
    if (m_socket.state() != QAbstractSocket::ConnectedState) {
        reply(i18n("Not connected to Home Assistant."), {});
        return;
    }
    const int id = m_nextId++;
    message.insert(u"id"_s, id);
    m_pendingRaw.insert(id, reply);
    m_socket.sendTextMessage(QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void HomeAssistant::onSocketMessage(const QString &text)
{
    m_lastMessage = QDateTime::currentDateTimeUtc();
    const QJsonObject message = QJsonDocument::fromJson(text.toUtf8()).object();
    const QString type = message.value("type"_L1).toString();

    if (type == "auth_required"_L1) {
        m_socket.sendTextMessage(QString::fromUtf8(QJsonDocument(QJsonObject{{u"type"_s, u"auth"_s}, {u"access_token"_s, m_accessToken}}).toJson(QJsonDocument::Compact)));
        return;
    }
    if (type == "auth_invalid"_L1) {
        // An access token can run out just then: get a new one once
        m_accessToken.clear();
        m_problem = m_retriedAuth || !m_longLivedToken.isEmpty() ? i18n("Home Assistant didn't accept the sign-in. Sign in again.") : QString();
        const bool retry = !m_retriedAuth && m_longLivedToken.isEmpty();
        m_retriedAuth = true;
        m_socket.close();
        if (retry) {
            QTimer::singleShot(1000, this, &HomeAssistant::openSocket);
        }
        return;
    }
    if (type == "auth_ok"_L1) {
        m_reconnect.setInterval(0);
        m_heartbeat.start();
        setConnected(true);
        const int id = m_nextId;
        sendMessage({{u"type"_s, u"subscribe_entities"_s}, {u"entity_ids"_s, QJsonArray::fromStringList(m_watched)}}, [this](const QString &error, const QJsonObject &) {
            if (!error.isEmpty()) {
                setConnected(true, error);
            }
        });
        m_subscriptionId = id;
        return;
    }

    const int id = message.value("id"_L1).toInt();
    if (type == "result"_L1) {
        if (const auto raw = m_pendingRaw.take(id)) {
            const bool success = message.value("success"_L1).toBool();
            raw(success ? QString() : message.value("error"_L1).toObject().value("message"_L1).toString(i18n("Home Assistant refused.")),
                message.value("result"_L1));
            return;
        }
        if (const auto reply = m_pending.take(id)) {
            const bool success = message.value("success"_L1).toBool();
            reply(success ? QString() : message.value("error"_L1).toObject().value("message"_L1).toString(i18n("Home Assistant refused.")),
                  message.value("result"_L1).toObject());
        }
        return;
    }
    if (type == "pong"_L1) {
        return;
    }
    if (type == "event"_L1 && id == m_subscriptionId) {
        const QJsonObject event = message.value("event"_L1).toObject();
        // "a": entities as they are, when watching starts; "c": changes, with the new state under "+"
        const QJsonObject added = event.value("a"_L1).toObject();
        for (auto it = added.begin(); it != added.end(); ++it) {
            const QJsonObject entity = it.value().toObject();
            const QString state = entity.value("s"_L1).toString();
            m_states.insert(it.key(), state);
            Q_EMIT entityLoaded(it.key(), state, entity.value("lc"_L1).toDouble());
        }
        const QJsonObject changes = event.value("c"_L1).toObject();
        for (auto it = changes.begin(); it != changes.end(); ++it) {
            const QJsonObject change = it.value().toObject().value("+"_L1).toObject();
            if (!change.contains("s"_L1)) {
                continue;
            }
            const QString state = change.value("s"_L1).toString();
            const QString previous = m_states.value(it.key());
            m_states.insert(it.key(), state);
            Q_EMIT entityChanged(it.key(), state, previous);
        }
    }
}
