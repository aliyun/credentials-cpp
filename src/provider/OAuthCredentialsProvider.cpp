#include <alibabacloud/credentials/AuthUtil.hpp>
#include <alibabacloud/credentials/CredentialPath.hpp>
#include <alibabacloud/credentials/Exception.hpp>
#include <alibabacloud/credentials/provider/OAuthCredentialsProvider.hpp>
#include <darabonba/Core.hpp>
#include <darabonba/encode/Encoder.hpp>
#include <darabonba/http/Query.hpp>
#include <memory>

namespace AlibabaCloud {
namespace Credentials {

const std::string OAuthCredentialsProvider::OAUTH_FETCH_ERROR_MSG =
    "Failed to get credentials from OAuth token endpoint.";

bool OAuthCredentialsProvider::refreshCredential() const {
  // OAuth 2.0 Client Credentials flow

  // 使用 getNewRequest 创建带 User-Agent 的请求（对应 Python SDK）
  auto req = AuthUtil::getNewRequest(AuthUtil::getEndpointUrl(tokenEndpoint_));
  req.setMethod("POST");

  req.getHeaders()["Content-Type"] = "application/x-www-form-urlencoded";

  // Build OAuth request body
  std::string body =
      "grant_type=client_credentials"
      "&client_id=" +
      Darabonba::Encode::Encoder::urlEncode(clientId_) +
      "&client_secret=" + Darabonba::Encode::Encoder::urlEncode(clientSecret_);

  // Use std::string directly instead of shared_ptr
  req.setBody(body);

  // 使用保存的超时配置
  Darabonba::RuntimeOptions runtime;
  runtime.setConnectTimeout(connectTimeout_);
  runtime.setReadTimeout(readTimeout_);
  auto future = Darabonba::Core::doAction(req, runtime);
  auto resp = future.get();

  if (resp->getStatusCode() != 200) {
    throw CredentialException(OAUTH_FETCH_ERROR_MSG + " Status code is " +
                               std::to_string(resp->getStatusCode()) +
                               ". Body is " +
                               Darabonba::Stream::readAsString(resp->getBody()));
  }

  auto result = Darabonba::Stream::readAsJSON(resp->getBody());

  if (result.contains("error")) {
    throw CredentialException(
        OAUTH_FETCH_ERROR_MSG +
        " Error: " + result["error"].get<std::string>() +
        (result.contains("error_description")
             ? ", Description: " +
                   result["error_description"].get<std::string>()
             : ""));
  }

  const auto accessToken = result.value("access_token", std::string());
  const auto accessKeyId = result.value("access_key_id", std::string());
  const auto accessKeySecret = result.value("access_key_secret", std::string());
  const auto securityToken = result.value("security_token", std::string());
  const bool hasAccessKeys = !accessKeyId.empty() && !accessKeySecret.empty();

  Models::CredentialModel snapshot;
  std::string material;
  if (hasAccessKeys && !securityToken.empty()) {
    snapshot.setAccessKeyId(accessKeyId).setAccessKeySecret(accessKeySecret)
        .setSecurityToken(securityToken).setType(Constant::STS);
    material = CredentialPath::TYPE_STS;
  } else if (!accessToken.empty()) {
    snapshot.setBearerToken(accessToken).setType(Constant::BEARER);
    material = CredentialPath::TYPE_BEARER;
  } else {
    throw CredentialException(OAUTH_FETCH_ERROR_MSG + " No usable credential in the response.");
  }
  snapshot.setProviderName(getProviderName()).setCredentialPath(CredentialPath::appendAction(
      inputSource_.getProviderName(), CredentialPath::ACTION_OAUTH, material));

  const int64_t expiresIn = result.value("expires_in", int64_t{3600});
  credential_ = std::move(snapshot);
  expiration_ = static_cast<int64_t>(time(nullptr)) + expiresIn;

  return true;
}

} // namespace Credentials
} // namespace AlibabaCloud
