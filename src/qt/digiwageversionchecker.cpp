// Copyright (c) 2018-2023 The Qtum Core developers
// Copyright (c) 2026 The DigiWage developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <qt/digiwageversionchecker.h>
#include <clientversion.h>

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimer>

DigiWageVersionChecker::DigiWageVersionChecker(QObject *parent) : QObject(parent)
{
    currentVersion = Version(CLIENT_VERSION_MAJOR, CLIENT_VERSION_MINOR, CLIENT_VERSION_BUILD);
}

DigiWageVersionChecker::~DigiWageVersionChecker() = default;

void DigiWageVersionChecker::checkAsync()
{
    if (!m_manager) {
        m_manager = new QNetworkAccessManager(this);
    }
    QNetworkRequest request{QUrl(DIGIWAGE_RELEASES_API)};
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setHeader(QNetworkRequest::UserAgentHeader, "DigiWage-Qt");
    QNetworkReply* reply = m_manager->get(request);
    // Give up after 30 s (QNetworkRequest::setTransferTimeout needs Qt 5.15).
    QTimer::singleShot(30000, reply, &QNetworkReply::abort);
    connect(reply, &QNetworkReply::finished, this, [this, reply] { onFinished(reply); });
}

void DigiWageVersionChecker::onFinished(QNetworkReply* reply)
{
    reply->deleteLater();
    if (reply->error() != QNetworkReply::NoError) return;
    // Cap the response size; the releases list is small.
    const QByteArray body = reply->read(2 * 1024 * 1024);
    const Version latest = parseReleases(body);
    if (latest > currentVersion) {
        Q_EMIT newVersionAvailable(QString("%1.%2.%3").arg(latest._major).arg(latest._minor).arg(latest._revision));
    }
}

Version DigiWageVersionChecker::parseReleases(const QByteArray& json)
{
    Version best;
    const QJsonDocument doc = QJsonDocument::fromJson(json);
    if (!doc.isArray()) return best;
    // Tags like "v3.1.0" or "3.1.0"; drafts and pre-releases are ignored.
    static const QRegularExpression tag_re("^v?([0-9]+)\\.([0-9]+)(?:\\.([0-9]+))?$");
    for (const QJsonValue& value : doc.array()) {
        const QJsonObject rel = value.toObject();
        if (rel.value("draft").toBool() || rel.value("prerelease").toBool()) continue;
        const QRegularExpressionMatch m = tag_re.match(rel.value("tag_name").toString());
        if (!m.hasMatch()) continue;
        const Version v(m.captured(1).toInt(), m.captured(2).toInt(), m.captured(3).toInt());
        if (v > best) best = v;
    }
    return best;
}
