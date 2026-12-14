#ifndef ALIBABACLOUD_CREDENTIALS_CLOUDSSOCREDENTIALSPROVIDER_HPP_
#define ALIBABACLOUD_CREDENTIALS_CLOUDSSOCREDENTIALSPROVIDER_HPP_

#include <memory>
#include <string>

#include <darabonba/Env.hpp>

#include <alibabacloud/credentials/Constant.hpp>
#include <alibabacloud/credentials/CredentialPath.hpp>
#include <alibabacloud/credentials/Model.hpp>
#include <alibabacloud/credentials/provider/NeedFreshProvider.hpp>

ALIBABACLOUD_CREDENTIALS_SUPPRESS_STL_WARNING_PUSH

namespace AlibabaCloud {
namespace Credentials {

class ALIBABACLOUD_CREDENTIALS_EXPORT CloudSSOCredentialsProvider : public NeedFreshProvider,
                                     std::enable_shared_from_this<CloudSSOCredentialsProvider> {
public:
  CloudSSOCredentialsProvider(std::shared_ptr<Models::Config> config)
      : roleName_(config->hasRoleName() && !config->getRoleName().empty()
                      ? config->getRoleName()
                      : Darabonba::Env::getEnv(Constant::ENV_CLOUD_SSO_ROLE_NAME)),
        regionId_(config->getRegionId()),
        connectTimeout_(config->hasConnectTimeout() ? config->getConnectTimeout() : 10000),
        readTimeout_(config->hasTimeout() ? config->getTimeout() : 5000) {
    if (!config->getStsEndpoint().empty() && config->getStsEndpoint() != "sts.aliyuncs.com") {
      endpointOverride_.setProviderName(config->getStsEndpoint());
    }
  }

  CloudSSOCredentialsProvider(const std::string &roleName,
                               const std::string &regionId = "cn-hangzhou")
      : roleName_(roleName), regionId_(regionId) {

  }

  virtual ~CloudSSOCredentialsProvider() {}
  
  /**
   * @brief Get provider name
   */
  std::string getProviderName() const override { return Constant::CLOUD_SSO; }

private:
  virtual bool refreshCredential() const override;

  static const std::string CLOUD_SSO_ENDPOINT;
  static const std::string CLOUD_SSO_FETCH_ERROR_MSG;

  // Reuse the former private model slot to keep the provider layout.
  Models::CredentialModel endpointOverride_;
  std::string roleName_;
  std::string regionId_ = "cn-hangzhou";
  int64_t connectTimeout_ = 10000;  // Connection timeout in milliseconds
  int64_t readTimeout_ = 5000;      // Read timeout in milliseconds
};

} // namespace Credentials
} // namespace AlibabaCloud

ALIBABACLOUD_CREDENTIALS_SUPPRESS_STL_WARNING_POP

#endif
