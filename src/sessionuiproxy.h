/*
    SPDX-FileCopyrightText: 2009 Andras Mantia <amantia@kde.org>

    SPDX-License-Identifier: LGPL-2.0-or-later
*/

#pragma once

#include "ksmtp_export.h"

#include <QList>
#include <QSharedPointer>
#include <QSslConfiguration>
#include <QSslError>

namespace KSmtp
{
/*!
 * \class KSmtp::SessionUiProxy
 * \inmodule KSMTP
 * \inheaderfile KSMTP/SessionUiProxy
 *
 * \brief Interface to display communication errors and wait for user feedback. */
class KSMTP_EXPORT SessionUiProxy
{
public:
    /*!
     * \typealias KSmtp::SessionUiProxy::Ptr
     */
    using Ptr = QSharedPointer<SessionUiProxy>;

    /*!
     */
    virtual ~SessionUiProxy();
    /*!
     * Show the SSL \a errors reported for \a hostName and ask the user whether they should be ignored.
     *
     * \a configuration holds the peer certificate chain and the negotiated cipher.
     *
     * The recommended KDE UI is the following:
     * \code
     * #include <KIO/SslUi>
     * #include <KSslErrorUiData>
     *
     * class UiProxy : public KSmtp::SessionUiProxy
     * {
     * public:
     *     bool ignoreSslError(const QString &hostName, const QSslConfiguration &configuration, const QList<QSslError> &errors) override
     *     {
     *         return KIO::SslUi::askIgnoreSslErrors(KSslErrorUiData(hostName, configuration, errors), KIO::SslUi::RecallAndStoreRules);
     *     }
     * };
     * [...]
     * KSmtp::Session session(server, port);
     * session.setUiProxy(KSmtp::SessionUiProxy::Ptr(new UiProxy));
     * \endcode
     *
     * Returns true if the errors can be ignored.
     */
    virtual bool ignoreSslError(const QString &hostName, const QSslConfiguration &configuration, const QList<QSslError> &errors) = 0;
};
}
