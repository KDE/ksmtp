/*
  SPDX-FileCopyrightText: 2010 BetterInbox <contact@betterinbox.com>
  SPDX-FileContributor: Christophe Laveault <christophe@betterinbox.com>
  SPDX-FileContributor: Gregory Schlomoff <gregory.schlomoff@gmail.com>

  SPDX-License-Identifier: LGPL-2.1-or-later
*/

#include "smtptest.h"

#include "fakeserver.h"
#include "loginjob.h"
#include "sendjob.h"
#include "session.h"
#include <QTest>

void SmtpTest::testHello_data()
{
    QTest::addColumn<QList<QByteArray>>("scenario");
    QTest::addColumn<QString>("hostname");

    QList<QByteArray> scenario;
    scenario << FakeServer::greeting() << "C: EHLO 127.0.0.1"
             << "S: 250 Localhost ready to roll" << FakeServer::bye();
    QTest::newRow("EHLO OK") << scenario << QStringLiteral("127.0.0.1");

    scenario.clear();
    scenario << FakeServer::greeting() << "C: EHLO 127.0.0.1"
             << "S: 500 Command was not recognized"
             << "C: HELO 127.0.0.1"
             << "S: 250 Localhost ready to roll" << FakeServer::bye();
    QTest::newRow("EHLO unknown") << scenario << QStringLiteral("127.0.0.1");

    scenario.clear();
    scenario << FakeServer::greeting() << "C: EHLO 127.0.0.1"
             << "S: 502 Command not implemented"
             << "C: HELO 127.0.0.1"
             << "S: 250 Localhost ready to roll" << FakeServer::bye();
    QTest::newRow("EHLO not implemented") << scenario << QStringLiteral("127.0.0.1");

    scenario.clear();
    scenario << FakeServer::greeting() << "C: EHLO 127.0.0.1"
             << "S: 502 Command not implemented"
             << "C: HELO 127.0.0.1"
             << "S: 500 Command was not recognized" << FakeServer::bye();
    QTest::newRow("ERROR") << scenario << QStringLiteral("127.0.0.1");

    scenario.clear();
    scenario << FakeServer::greeting() << "C: EHLO random.stranger"
             << "S: 250 random.stranger ready to roll" << FakeServer::bye();
    QTest::newRow("EHLO hostname") << scenario << QStringLiteral("random.stranger");
}

void SmtpTest::testHello()
{
    QFETCH(QList<QByteArray>, scenario);
    QFETCH(QString, hostname);

    FakeServer fakeServer;
    fakeServer.setScenario(scenario);
    fakeServer.startAndWait();
    KSmtp::Session session(QStringLiteral("127.0.0.1"), 5989);
    session.setCustomHostname(hostname);
    QEventLoop loop;
    connect(&session, &KSmtp::Session::stateChanged, this, [&loop](auto state) {
        qDebug() << state;
        if (state == KSmtp::Session::NotAuthenticated || state == KSmtp::Session::Disconnected) {
            loop.quit();
        }
    });
    session.open();
    loop.exec();

    qDebug() << "### Session state is:" << session.state();

    QEXPECT_FAIL("ERROR", "Expected failure if HELO command not recognized", Continue);
    QVERIFY2(session.state() == KSmtp::Session::NotAuthenticated, "Handshake failed");

    session.quit();
    if (session.state() != KSmtp::Session::Disconnected) {
        loop.exec();
    }

    QVERIFY(fakeServer.isAllScenarioDone());
    fakeServer.quit();
}

void SmtpTest::testLoginJob_data()
{
    QTest::addColumn<QList<QByteArray>>("scenario");
    QTest::addColumn<QString>("authMode");
    QTest::addColumn<int>("errorCode");

    QList<QByteArray> scenario;
    scenario << FakeServer::greetingAndEhlo() << "S: 250 AUTH PLAIN LOGIN"
             << "C: AUTH PLAIN AGxvZ2luAHBhc3N3b3Jk" // [\0 + "login" + \0 + "password"].toBase64()
             << "S: 235 Authenticated" << FakeServer::bye();
    QTest::newRow("Plain auth ok") << scenario << "Plain" << 0;

    scenario.clear();
    scenario << FakeServer::greetingAndEhlo() << "S: 250 AUTH PLAIN LOGIN"
             << "C: AUTH LOGIN"
             << "S: 334 VXNlcm5hbWU6" // "Username:".toBase64()
             << "C: bG9naW4=" // "login".toBase64()
             << "S: 334 UGFzc3dvcmQ6" // "Password:".toBase64()
             << "C: cGFzc3dvcmQ=" // "password".toBase64()
             << "S: 235 Authenticated" << FakeServer::bye();
    QTest::newRow("Login auth ok") << scenario << "Login" << 0;

    scenario.clear();
    scenario << FakeServer::greetingAndEhlo() << "S: 250 AUTH PLAIN"
             << "C: AUTH PLAIN AGxvZ2luAHBhc3N3b3Jk" // [\0 + "login" + \0 + "password"].toBase64()
             << "S: 235 Authenticated" << FakeServer::bye();
    QTest::newRow("Login not supported") << scenario << "Login" << 0;

    scenario.clear();
    scenario << FakeServer::greetingAndEhlo(false)
             // The login job won't even try to send AUTH, because it does not
             // have any mechanisms to use
             //<< "C: AUTH PLAIN AGxvZ2luAHBhc3N3b3Jk" // [\0 + "login" + \0 + "password"].toBase64()
             //<< "S: 235 Authenticated"
             << FakeServer::bye();
    QTest::newRow("Auth not supported") << scenario << "Login" << 100;

    scenario.clear();
    scenario << FakeServer::greetingAndEhlo() << "S: 250 AUTH PLAIN"
             << "C: AUTH PLAIN AGxvZ2luAHBhc3N3b3Jk" // [\0 + "login" + \0 + "password"].toBase64()
             << "S: 535 Authorization failed" << FakeServer::bye();
    QTest::newRow("Wrong password") << scenario << "Plain" << 100;
}

void SmtpTest::testLoginJob()
{
    QFETCH(QList<QByteArray>, scenario);
    QFETCH(QString, authMode);
    QFETCH(int, errorCode);

    KSmtp::LoginJob::AuthMode mode = KSmtp::LoginJob::UnknownAuth;
    if (authMode == QLatin1StringView("Plain")) {
        mode = KSmtp::LoginJob::Plain;
    } else if (authMode == QLatin1StringView("Login")) {
        mode = KSmtp::LoginJob::Login;
    }

    FakeServer fakeServer;
    fakeServer.setScenario(scenario);
    fakeServer.startAndWait();
    KSmtp::Session session(QStringLiteral("127.0.0.1"), 5989);
    session.setCustomHostname(QStringLiteral("127.0.0.1"));
    QEventLoop loop;
    connect(&session, &KSmtp::Session::stateChanged, this, [&loop](auto state) {
        if (state == KSmtp::Session::NotAuthenticated || state == KSmtp::Session::Disconnected) {
            loop.quit();
        }
    });
    session.open();
    loop.exec();

    auto login = new KSmtp::LoginJob(&session);
    login->setPreferredAuthMode(mode);
    login->setUserName(QStringLiteral("login"));
    login->setPassword(QStringLiteral("password"));
    login->exec();

    // Checking job error code:
#ifdef Q_OS_WIN
    QEXPECT_FAIL("Plain auth ok", "This is sadly broken on Windows", Continue);
    QEXPECT_FAIL("Login auth ok", "This is sadly broken on Windows", Continue);
    QEXPECT_FAIL("Login not supported", "This is sadly broken on Windows", Continue);
#endif
    QVERIFY2(login->error() == errorCode, "Unexpected LoginJob error code");

    // Checking session state:
    QEXPECT_FAIL("Auth not supported", "Expected failure if not authentication method supported", Continue);
    QEXPECT_FAIL("Wrong password", "Expected failure if wrong password", Continue);
#ifdef Q_OS_WIN
    QEXPECT_FAIL("Plain auth ok", "This is sadly broken on Windows", Continue);
    QEXPECT_FAIL("Login auth ok", "This is sadly broken on Windows", Continue);
    QEXPECT_FAIL("Login not supported", "This is sadly broken on Windows", Continue);
#endif
    QVERIFY2(session.state() == KSmtp::Session::Authenticated, "Authentication failed");

    session.quit();
    loop.exec();

#ifdef Q_OS_WIN
    QEXPECT_FAIL("Plain auth ok", "This is sadly broken on Windows", Continue);
    QEXPECT_FAIL("Login auth ok", "This is sadly broken on Windows", Continue);
    QEXPECT_FAIL("Login not supported", "This is sadly broken on Windows", Continue);
    QEXPECT_FAIL("Wrong password", "This is sadly broken on Windows", Continue);
#endif
    QVERIFY(fakeServer.isAllScenarioDone());

    fakeServer.quit();
}

void SmtpTest::testSendJob_data()
{
    QTest::addColumn<QList<QByteArray>>("scenario");
    QTest::addColumn<int>("errorCode");

    QList<QByteArray> scenario;
    scenario << FakeServer::greetingAndEhlo(false) << "C: MAIL FROM:<foo@bar.com>"
             << "S: 530 Not allowed" << FakeServer::bye();
    QTest::newRow("Send not allowed") << scenario << 100;

    scenario.clear();
    scenario << FakeServer::greetingAndEhlo(false) << "C: MAIL FROM:<foo@bar.com>"
             << "S: 250 ok"
             << "C: RCPT TO:<bar@foo.com>"
             << "S: 250 ok"
             << "C: DATA"
             << "S: 354 Ok go ahead"
             << "C: From: foo@bar.com"
             << "C: To: bar@foo.com"
             << "C: Hello world."
             << "C: .." // Single dot becomes two
             << "C: .." // Single dot becomes two
             << "C: ..." // Two dots become three
             << "C: ..Foo" // .Foo becomes ..Foo
             << "C: End"
             << "C: "
             << "C: ."
             << "S: 250 Ok transfer done" << FakeServer::bye();
    QTest::newRow("ok") << scenario << 0;

    scenario.clear();
}

void SmtpTest::testSendJob()
{
    QFETCH(QList<QByteArray>, scenario);
    QFETCH(int, errorCode);

    FakeServer fakeServer;
    fakeServer.setScenario(scenario);
    fakeServer.startAndWait();
    KSmtp::Session session(QStringLiteral("127.0.0.1"), 5989);
    session.setCustomHostname(QStringLiteral("127.0.0.1"));
    QEventLoop loop;
    connect(&session, &KSmtp::Session::stateChanged, this, [&loop](auto state) {
        if (state == KSmtp::Session::NotAuthenticated || state == KSmtp::Session::Disconnected) {
            loop.quit();
        }
    });
    session.open();
    loop.exec();

    auto send = new KSmtp::SendJob(&session);
    send->setData("From: foo@bar.com\r\nTo: bar@foo.com\r\nHello world.\r\n.\r\n.\r\n..\r\n.Foo\r\nEnd");
    send->setFrom(QStringLiteral("foo@bar.com"));
    send->addRecipients({QStringLiteral("bar@foo.com")});
    send->exec();

    // Checking job error code:
    QVERIFY2(send->error() == errorCode, qPrintable(QStringLiteral("Unexpected LoginJob error: ") + send->errorString()));

    session.quit();
    loop.exec();

    QVERIFY(fakeServer.isAllScenarioDone());
    fakeServer.quit();
}

void SmtpTest::testSendJobEai_data()
{
    QTest::addColumn<QList<QByteArray>>("scenario");
    QTest::addColumn<QString>("from");
    QTest::addColumn<QStringList>("to");
    QTest::addColumn<int>("errorCode");

    QList<QByteArray> scenario;

    // Server advertises SMTPUTF8; from-address has UTF-8 localpart.
    // The MAIL FROM command must carry the SMTPUTF8 parameter.
    scenario << FakeServer::greetingAndEhlo(true) << "S: 250 SMTPUTF8"
             << "C: MAIL FROM:<jøran@example.com> SMTPUTF8"
             << "S: 250 ok"
             << "C: RCPT TO:<arnt@example.com>"
             << "S: 250 ok"
             << "C: DATA"
             << "S: 354 Ok go ahead"
             << "C: Hello"
             << "C: "
             << "C: ."
             << "S: 250 Ok transfer done" << FakeServer::bye();
    QTest::newRow("smtputf8 utf8 from") << scenario << QStringLiteral("jøran@example.com") << QStringList{QStringLiteral("arnt@example.com")} << 0;

    // Server does not advertise SMTPUTF8; client detects this after EHLO and
    // fails immediately without attempting MAIL FROM.
    scenario.clear();
    scenario << FakeServer::greetingAndEhlo(false) << FakeServer::bye();
    QTest::newRow("smtputf8 rejected") << scenario << QStringLiteral("jøran@example.com") << QStringList{QStringLiteral("arnt@example.com")} << 100;

    // Recipient has a UTF-8 localpart; SMTPUTF8 is needed too.
    scenario.clear();
    scenario << FakeServer::greetingAndEhlo(true) << "S: 250 SMTPUTF8"
             << "C: MAIL FROM:<arnt@example.com> SMTPUTF8"
             << "S: 250 ok"
             << "C: RCPT TO:<jøran@example.com>"
             << "S: 250 ok"
             << "C: DATA"
             << "S: 354 Ok go ahead"
             << "C: Hello"
             << "C: "
             << "C: ."
             << "S: 250 Ok transfer done" << FakeServer::bye();
    QTest::newRow("smtputf8 utf8 recipient") << scenario << QStringLiteral("arnt@example.com") << QStringList{QStringLiteral("jøran@example.com")} << 0;

    // From-address has a Unicode domain; no UTF-8 localpart anywhere.
    // Domain must be punycode-encoded; no SMTPUTF8 parameter.
    scenario.clear();
    scenario << FakeServer::greetingAndEhlo(false) << "C: MAIL FROM:<info@xn--dmi-0na.fo>"
             << "S: 250 ok"
             << "C: RCPT TO:<arnt@example.com>"
             << "S: 250 ok"
             << "C: DATA"
             << "S: 354 Ok go ahead"
             << "C: Hello"
             << "C: "
             << "C: ."
             << "S: 250 Ok transfer done" << FakeServer::bye();
    QTest::newRow("punycode domain") << scenario << QStringLiteral("info@dømi.fo") << QStringList{QStringLiteral("arnt@example.com")} << 0;
}

void SmtpTest::testSendJobEai()
{
    QFETCH(QList<QByteArray>, scenario);
    QFETCH(QString, from);
    QFETCH(QStringList, to);
    QFETCH(int, errorCode);

    FakeServer fakeServer;
    fakeServer.setScenario(scenario);
    fakeServer.startAndWait();
    KSmtp::Session session(QStringLiteral("127.0.0.1"), 5989);
    session.setCustomHostname(QStringLiteral("127.0.0.1"));
    QEventLoop loop;
    connect(&session, &KSmtp::Session::stateChanged, this, [&loop](auto state) {
        if (state == KSmtp::Session::NotAuthenticated || state == KSmtp::Session::Disconnected) {
            loop.quit();
        }
    });
    session.open();
    loop.exec();

    auto send = new KSmtp::SendJob(&session);
    send->setData("Hello");
    send->setFrom(from);
    send->addRecipients(to);
    send->exec();

    QVERIFY2(send->error() == errorCode, qPrintable(QStringLiteral("Unexpected SendJob error: ") + send->errorString()));

    session.quit();
    if (session.state() != KSmtp::Session::Disconnected) {
        loop.exec();
    }

    QVERIFY(fakeServer.isAllScenarioDone());
    fakeServer.quit();
}

SmtpTest::SmtpTest() = default;

void SmtpTest::initTestCase()
{
}

void SmtpTest::cleanupTestCase()
{
}

QTEST_MAIN(SmtpTest)

#include "moc_smtptest.cpp"
