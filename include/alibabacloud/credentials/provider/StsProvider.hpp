#ifndef ALIBABACLOUD_CREDENTIALS_STSPROVIDER_HPP_
#define ALIBABACLOUD_CREDENTIALS_STSPROVIDER_HPP_

#include <memory>
#include <string>

#include <darabonba/Env.hpp>

#include <alibabacloud/credentials/Constant.hpp>
#include <alibabacloud/credentials/CredentialPath.hpp>
#include <alibabacloud/credentials/Model.hpp>
#include <alibabacloud/credentials/provider/Provider.hpp>

ALIBABACLOUD_CREDENTIALS_SUPPRESS_STL_WARNING_PUSH

namespace AlibabaCloud {
namespace Credentials {
class ALIBABACLOUD_CREDENTIALS_EXPORT StsProvider : public Provider {
public:
  StsProvider(std::shared_ptr<Models::Config> config) {
    std::string accessKeyId = config->getAccessKeyId();
    std::string accessKeySecret = config->getAccessKeySecret();
    std::string securityToken = config->getSecurityToken();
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
    if (securityToken.empty()) {
      securityToken = Darabonba::Env::getEnv("ALIBABA_CLOUD_SECURITY_TOKEN");
      ++envCount;
    } else {
      ++explicitCount;
    }
    credential_.setAccessKeyId(accessKeyId)
        .setAccessKeySecret(accessKeySecret)
        .setSecurityToken(securityToken)
        .setType(Constant::STS)
        .setCredentialPath(CredentialPath::materialSource(explicitCount, envCount) +
                           "," + CredentialPath::TYPE_STS);
  }
  StsProvider(
      const std::string &accessKeyId, const std::string &accessKeySecret,
      const std::string &securityToken,
      const std::string &source = CredentialPath::SOURCE_PARAMS) {
    credential_.setAccessKeyId(accessKeyId)
        .setAccessKeySecret(accessKeySecret)
        .setSecurityToken(securityToken)
        .setType(Constant::STS)
        .setCredentialPath(source + "," + CredentialPath::TYPE_STS);
  }

  virtual ~StsProvider() {}

  virtual Models::CredentialModel getCredential() const override {
    return credential_;
  }
  
  /**
   * @brief Get provider name
   */
  std::string getProviderName() const override { return Constant::STS; }

protected:
  mutable Models::CredentialModel credential_;
};
} // namespace Credentials

} // namespace AlibabaCloud

ALIBABACLOUD_CREDENTIALS_SUPPRESS_STL_WARNING_POP

#endif
