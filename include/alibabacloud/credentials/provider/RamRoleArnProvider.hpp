#ifndef ALIBABACLOUD_CREDENTIALS_RAMROLEARNPROVIDER_HPP_
#define ALIBABACLOUD_CREDENTIALS_RAMROLEARNPROVIDER_HPP_

#include <string>

#include <darabonba/Env.hpp>

#include <alibabacloud/credentials/Constant.hpp>
#include <alibabacloud/credentials/Model.hpp>
#include <alibabacloud/credentials/provider/RefreshableProvider.hpp>

ALIBABACLOUD_CREDENTIALS_SUPPRESS_STL_WARNING_PUSH

namespace AlibabaCloud {
namespace Credentials {

class ALIBABACLOUD_CREDENTIALS_EXPORT RamRoleArnProvider : public RefreshableProvider {
public:
  RamRoleArnProvider(std::shared_ptr<Models::Config> config,
                     StaleValueBehavior behavior = StaleValueBehavior::STRICT_,
                     std::shared_ptr<PrefetchStrategy> strategy = std::make_shared<NonBlockingPrefetch>());

  // Resolve the source on every refresh. The config supplies role options
  // (including ExternalId) and must not also specify source credentials.
  RamRoleArnProvider(const Models::Config &config,
                     std::shared_ptr<Provider> innerProvider,
                     StaleValueBehavior behavior = StaleValueBehavior::STRICT_,
                     std::shared_ptr<PrefetchStrategy> strategy = std::make_shared<NonBlockingPrefetch>());

  RamRoleArnProvider(const std::string &accessKeyId,
                     const std::string &accessKeySecret,
                     const std::string &roleArn,
                     const std::string &roleSessionName = "credentials-cpp-session",
                     std::shared_ptr<std::string> policy = nullptr,
                     int64_t durationSeconds = 3600,
                     const std::string &regionId = "cn-hangzhou",
                     const std::string &stsEndpoint = "sts.aliyuncs.com",
                     StaleValueBehavior behavior = StaleValueBehavior::STRICT_,
                     std::shared_ptr<PrefetchStrategy> strategy = std::make_shared<NonBlockingPrefetch>());

  /**
   * @brief Construct from an inner credentials provider.
   *
   * The inner provider supplies the base material for AssumeRole on every
   * refresh. Its credential path is extended with ",r,t" so the returned
   * snapshot reports the complete acquisition chain (for example
   * "e,a,r,t"). Nested providers keep every observed action in order.
   */
  RamRoleArnProvider(std::shared_ptr<Provider> innerProvider,
                     const std::string &roleArn,
                     const std::string &roleSessionName = "credentials-cpp-session",
                     std::shared_ptr<std::string> policy = nullptr,
                     int64_t durationSeconds = 3600,
                     const std::string &regionId = "cn-hangzhou",
                     const std::string &stsEndpoint = "sts.aliyuncs.com",
                     StaleValueBehavior behavior = StaleValueBehavior::STRICT_,
                     std::shared_ptr<PrefetchStrategy> strategy = std::make_shared<NonBlockingPrefetch>());

  virtual ~RamRoleArnProvider() = default;

  /**
   * @brief Get provider name
   */
  std::string getProviderName() const override { return Constant::RAM_ROLE_ARN; }

protected:
  /**
   * @brief Implement credential refresh logic
   */
  virtual RefreshResult doRefresh() const override;

  /**
   * @brief Calculate stale time (expiration - 15 minutes)
   */
  int64_t getStaleTime(int64_t expiration) const;

private:
  /**
   * @brief Resolve the base material and its credential path for one refresh.
   */
  void resolveBaseCredential(std::string &accessKeyId,
                             std::string &accessKeySecret,
                             std::string &securityToken,
                             std::string &credentialPath) const;

  std::string accessKeyId_;
  std::string accessKeySecret_;
  std::string roleArn_;
  std::string roleSessionName_;
  std::shared_ptr<std::string> policy_ = nullptr;
  int64_t durationSeconds_ = 3600;
  std::string regionId_ = "cn-hangzhou";
  std::string stsEndpoint_ = "sts.aliyuncs.com";
  bool enableVpc_ = false;
  int64_t connectTimeout_ = 10000;  // Connection timeout in milliseconds
  int64_t readTimeout_ = 5000;      // Read timeout in milliseconds
};

} // namespace Credentials
} // namespace AlibabaCloud

ALIBABACLOUD_CREDENTIALS_SUPPRESS_STL_WARNING_POP

#endif