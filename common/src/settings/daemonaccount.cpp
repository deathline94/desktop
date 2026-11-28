// Copyright (c) 2026 Private Internet Access, Inc.
//
// This file is part of the Private Internet Access Desktop Client.
//
// The Private Internet Access Desktop Client is free software: you can
// redistribute it and/or modify it under the terms of the GNU General Public
// License as published by the Free Software Foundation, either version 3 of
// the License, or (at your option) any later version.
//
// The Private Internet Access Desktop Client is distributed in the hope that
// it will be useful, but WITHOUT ANY WARRANTY; without even the implied
// warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with the Private Internet Access Desktop Client.  If not, see
// <https://www.gnu.org/licenses/>.

#include "../common.h"
#include "daemonaccount.h"

#ifdef Q_OS_WIN
#include <kapps_core/src/winapi.h>
#include <dpapi.h>
#include <memory>
#pragma comment(lib, "crypt32.lib")

namespace
{
    DATA_BLOB dataBlob(QByteArray &data)
    {
        return {static_cast<DWORD>(data.size()), reinterpret_cast<BYTE *>(data.data())};
    }
}

bool DaemonAccount::rememberPassword(const QString &username, const QString &password)
{
    QByteArray utf8 = password.toUtf8();
    auto input = dataBlob(utf8);
    QByteArray accountId = username.toUtf8();
    auto entropy = dataBlob(accountId);
    DATA_BLOB encrypted{};
    // Scope decryption to the service's Windows identity and bind it to the PIA account.
    const bool saved = ::CryptProtectData(&input, nullptr, &entropy, nullptr, nullptr,
                                         CRYPTPROTECT_UI_FORBIDDEN, &encrypted);
    ::SecureZeroMemory(input.pbData, input.cbData);
    if(!saved)
        return false;

    std::unique_ptr<BYTE, decltype(&::LocalFree)> owner{encrypted.pbData, ::LocalFree};
    protectedLogin(QString::fromLatin1(QByteArray::fromRawData(
        reinterpret_cast<const char *>(encrypted.pbData), encrypted.cbData).toBase64()));
    return true;
}

QString DaemonAccount::rememberedPassword() const
{
    const auto &stored = protectedLogin();
    if(stored.isEmpty())
        return {};

    QByteArray encrypted = QByteArray::fromBase64(stored.toLatin1());
    auto input = dataBlob(encrypted);
    QByteArray accountId = username().toUtf8();
    auto entropy = dataBlob(accountId);
    DATA_BLOB clear{};
    if(!::CryptUnprotectData(&input, nullptr, &entropy, nullptr, nullptr,
                             CRYPTPROTECT_UI_FORBIDDEN, &clear))
        return {};

    std::unique_ptr<BYTE, decltype(&::LocalFree)> owner{clear.pbData, ::LocalFree};
    QString password = QString::fromUtf8(reinterpret_cast<const char *>(clear.pbData), clear.cbData);
    ::SecureZeroMemory(clear.pbData, clear.cbData);
    return password;
}
#endif

const std::unordered_set<QString> &DaemonAccount::sensitiveProperties()
{
    static const std::unordered_set<QString> _sensitiveProperties
    {
        QStringLiteral("password"),
        QStringLiteral("protectedLogin"),
        QStringLiteral("token"),
        QStringLiteral("openvpnUsername"),
        QStringLiteral("openvpnPassword"),
        QStringLiteral("clientId"),
        QStringLiteral("portForwardPayload"),
        QStringLiteral("portForwardSignature"),
        // Clients don't need the dedicated IPs object at all, they observe
        // these through the DIP regions.  This protects the tokens (the other
        // information is present in the DIP regions).
        QStringLiteral("dedicatedIps")
    };
    return _sensitiveProperties;
}

DaemonAccount::DaemonAccount()
    : NativeJsonObject(DiscardUnknownProperties)
{

}

bool DaemonAccount::validateToken(const QString& token)
{
    static const QRegularExpression validToken(QStringLiteral("^[0-9A-Fa-f]+$"));
    return token.isEmpty() || validToken.match(token).hasMatch();
}
