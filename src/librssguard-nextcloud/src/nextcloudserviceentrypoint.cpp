// For license of this file, see <project-root-folder>/LICENSE.md.

#include "src/nextcloudserviceentrypoint.h"

#include "src/definitions.h"
#include "src/gui/formeditnextcloudaccount.h"
#include "src/nextcloudnetworkfactory.h"
#include "src/nextcloudserviceroot.h"

#include <librssguard/database/databasequeries.h>
#include <librssguard/definitions/definitions.h>
#include <librssguard/miscellaneous/application.h>
#include <librssguard/exceptions/networkexception.h>
#include <librssguard/miscellaneous/iconfactory.h>
#include <librssguard/miscellaneous/systemfactory.h>

NextcloudServiceEntryPoint::NextcloudServiceEntryPoint(QObject* parent) : QObject(parent) {}

NextcloudServiceEntryPoint::~NextcloudServiceEntryPoint() {
  qDebugNN << LOGSEC_NEXTCLOUD << "Destructing" << QUOTE_W_SPACE(QSL(SERVICE_CODE_NEXTCLOUD)) << "plugin.";
}

ServiceRoot* NextcloudServiceEntryPoint::createNewRoot() const {
  FormEditNextcloudAccount form_acc(qApp->mainFormWidget());

  return form_acc.addEditAccount<NextcloudServiceRoot>();
}

QList<ServiceRoot*> NextcloudServiceEntryPoint::initializeSubtree() const {
  return DatabaseQueries::getAccounts<NextcloudServiceRoot>(code());
}

QString NextcloudServiceEntryPoint::name() const {
  return QSL("Nextcloud News");
}

QString NextcloudServiceEntryPoint::code() const {
  return QSL(SERVICE_CODE_NEXTCLOUD);
}

QString NextcloudServiceEntryPoint::description() const {
  return QObject::tr("The News app is an RSS/Atom feed aggregator. "
                     "It is part of Nextcloud suite. This plugin implements %1 API.")
    .arg(QSL(NEXTCLOUD_API_VERSION));
}

QString NextcloudServiceEntryPoint::author() const {
  return QSL(APP_AUTHOR);
}

QIcon NextcloudServiceEntryPoint::icon() const {
  return qApp->icons()->miscIcon(QSL("nextcloud"));
}

QString NextcloudServiceEntryPoint::testAccount(const QString& url,
                                                const QString& username,
                                                const QString& password) const {
  NextcloudNetworkFactory factory;

  factory.setUrl(url);
  factory.setAuthUsername(username);
  factory.setAuthPassword(password);

  try {
    const QString version = factory.status(QNetworkProxy(QNetworkProxy::ProxyType::DefaultProxy));

    if (version.isEmpty()) {
      return tr("Ce serveur répond, mais l'application News ne semble pas installée.");
    }
    if (!SystemFactory::isVersionEqualOrNewer(version, QSL(NEXTCLOUD_MIN_VERSION))) {
      return tr("Nextcloud News %1 est trop ancien : il faut au moins la version %2.")
        .arg(version, QSL(NEXTCLOUD_MIN_VERSION));
    }
  }
  catch (const NetworkException& ex) {
    switch (ex.networkError()) {
      case QNetworkReply::NetworkError::AuthenticationRequiredError:
      case QNetworkReply::NetworkError::ContentAccessDenied:
        return tr("Identifiant ou mot de passe refusé. Avec la double authentification, il faut un mot de passe "
                  "d'application.");
      case QNetworkReply::NetworkError::ContentNotFoundError:
        return tr("L'application News est introuvable à cette adresse.");
      case QNetworkReply::NetworkError::HostNotFoundError:
        return tr("Serveur introuvable. Vérifiez l'adresse.");
      default:
        return ex.message();
    }
  }
  catch (const ApplicationException& ex) {
    return ex.message();
  }

  return {};
}

QObject* NextcloudServiceEntryPoint::createAccount(const QString& url,
                                                   const QString& username,
                                                   const QString& password) const {
  auto* root = new NextcloudServiceRoot();

  root->network()->setUrl(url);
  root->network()->setAuthUsername(username);
  root->network()->setAuthPassword(password);
  root->saveAccountDataToDatabase();
  return root;
}
