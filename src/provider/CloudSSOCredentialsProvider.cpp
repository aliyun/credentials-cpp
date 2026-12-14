#include <alibabacloud/credentials/AuthUtil.hpp>
#include <alibabacloud/credentials/Exception.hpp>
#include <alibabacloud/credentials/provider/CloudSSOCredentialsProvider.hpp>
#include <darabonba/Core.hpp>
#include <darabonba/http/Query.hpp>
#include <memory>

namespace AlibabaCloud {
namespace Credentials {

const std::string CloudSSOCredentialsProvider::CLOUD_SSO_ENDPOINT =
    "cloudsso.aliyuncs.com";
const std::string CloudSSOCredentialsProvider::CLOUD_SSO_FETCH_ERROR_MSG =
    "Failed to get credentials from Cloud SSO service.";

bool CloudSSOCredentialsProvider::refreshCredential() const {
  Darabonba::Http::Query query = {
      {"Action", "GetRoleCredentials"},
      {"Format", "JSON"},
      {"Version", "2021-05-15"},
      {"RegionId", regionId_},
      {"RoleName", roleName_},
      {"Timestamp", gmt_datetime()},
      {"SignatureNonce", Darabonba::Core::uuid()},
  };

  // 使用 getNewRequest 创建带 User-Agent 的请求（对应 Python SDK）
  const auto endpoint = endpointOverride_.hasProviderName()
      ? endpointOverride_.getProviderName() : CLOUD_SSO_ENDPOINT;
  std::string url = AuthUtil::getEndpointUrl(endpoint) + "/";
  auto req = AuthUtil::getNewRequest(url);
  req.setQuery(std::move(query));

  // 使用保存的超时配置
  Darabonba::RuntimeOptions runtime;
  runtime.setConnectTimeout(connectTimeout_);
  runtime.setReadTimeout(readTimeout_);
  auto future = Darabonba::Core::doAction(req, runtime);
  auto resp = future.get();
  if (resp->getStatusCode() != 200) {
    throw CredentialException(CLOUD_SSO_FETCH_ERROR_MSG + " Status code is " +
                               std::to_string(resp->getStatusCode()) +
                               ". Body is " +
                               Darabonba::Stream::readAsString(resp->getBody()));
  }

  auto result = Darabonba::Stream::readAsJSON(resp->getBody());
  if (result.contains("Code") &&
      result["Code"].get<std::string>() != "Success") {
    throw CredentialException(CLOUD_SSO_FETCH_ERROR_MSG +
                               " Response: " + result.dump());
  }

  auto &credential = result["RoleCredentials"];
  std::string accessKeyId = credential["AccessKeyId"].get<std::string>();
  std::string accessKeySecret =
      credential["AccessKeySecret"].get<std::string>();
  std::string securityToken = credential["SecurityToken"].get<std::string>();
  auto expiration = strtotime(credential["Expiration"].get<std::string>());

  Models::CredentialModel snapshot;
  snapshot.setAccessKeyId(accessKeyId)
      .setAccessKeySecret(accessKeySecret)
      .setSecurityToken(securityToken)
      .setType(Constant::CLOUD_SSO)
      .setProviderName(getProviderName())
      .setCredentialPath(CredentialPath::appendAction(
          CredentialPath::SOURCE_PARAMS, CredentialPath::ACTION_CLOUD_SSO, CredentialPath::TYPE_STS));
  credential_ = std::move(snapshot);
  expiration_ = expiration;
  return true;
}

} // namespace Credentials
} // namespace AlibabaCloud
