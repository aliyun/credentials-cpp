#ifndef ALIBABACLOUD_CREDENTIALS_ACCESSKEYPROVIDER_HPP_
#define ALIBABACLOUD_CREDENTIALS_ACCESSKEYPROVIDER_HPP_

#include <memory>
#include <string>

#include <darabonba/Env.hpp>

#include <alibabacloud/credentials/Constant.hpp>
#include <alibabacloud/credentials/CredentialPath.hpp>
#include <alibabacloud/credentials/Model.hpp>
#include <alibabacloud/credentials/provider/Provider.hpp>

namespace AlibabaCloud {
namespace Credentials {

class ALIBABACLOUD_CREDENTIALS_EXPORT AccessKeyProvider : public Provider {
public:
  AccessKeyProvider(std::shared_ptr<Models::Config> config) {
    std::string accessKeyId = config->getAccessKeyId();
    std::string accessKeySecret = config->getAccessKeySecret();
    int explicitCount = 0;
    int envCount = 0;
    if (accessKeyId.empty()) {
      accessKeyId = Darabonba::Env::getEnv("ALIBABA_CLOUD_ACCESS_KEY_ID");
      ++envCount;
    } else {
      ++explicitCount;
    }
    if (accessKeySecret.empty()) {
      accessKeySecret = Darabonba::Env::getEnv("ALIBABA_CLOUD_ACCESS_KEY_SECRET");
      ++envCount;
    } else {
      ++explicitCount;
    }
    credential_.setAccessKeyId(accessKeyId)
        .setAccessKeySecret(accessKeySecret)
        .setType(Constant::ACCESS_KEY)
        .setCredentialPath(CredentialPath::materialSource(explicitCount, envCount) +
                           "," + CredentialPath::TYPE_AK);
  }
  AccessKeyProvider(
      const std::string &accessKeyId, const std::string &accessKeySecret,
      const std::string &source = CredentialPath::SOURCE_PARAMS) {
    credential_.setAccessKeyId(accessKeyId)
        .setAccessKeySecret(accessKeySecret)
        .setType(Constant::ACCESS_KEY)
        .setCredentialPath(source + "," + CredentialPath::TYPE_AK);
  }
  virtual ~AccessKeyProvider() {}

  virtual Models::CredentialModel getCredential() const override {
    return credential_;
  }
  
  /**
   * @brief Get provider name
   */
  std::string getProviderName() const override { return Constant::ACCESS_KEY; }

protected:
  mutable Models::CredentialModel credential_;
};
} // namespace Credentials

} // namespace AlibabaCloud
#endif
