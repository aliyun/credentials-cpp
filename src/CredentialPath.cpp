#include <vector>

#include <alibabacloud/credentials/CredentialPath.hpp>

namespace AlibabaCloud {
namespace Credentials {

const std::string CredentialPath::SOURCE_PARAMS = "p";
const std::string CredentialPath::SOURCE_ENV = "e";
const std::string CredentialPath::SOURCE_SYSTEM = "j";
const std::string CredentialPath::SOURCE_SDK = "s";
const std::string CredentialPath::SOURCE_CLI = "c";
const std::string CredentialPath::SOURCE_INSTANCE = "i";
const std::string CredentialPath::SOURCE_OIDC_FILE = "o";
const std::string CredentialPath::SOURCE_RSA_FILE = "k";
const std::string CredentialPath::SOURCE_URI = "h";
const std::string CredentialPath::SOURCE_EXTERNAL = "x";
const std::string CredentialPath::SOURCE_MATERIAL = "m";
const std::string CredentialPath::SOURCE_UNKNOWN = "u";

const std::string CredentialPath::ACTION_INSTANCE_ROLE = "f";
const std::string CredentialPath::ACTION_OIDC = "w";
const std::string CredentialPath::ACTION_ASSUME_ROLE = "r";
const std::string CredentialPath::ACTION_CLOUD_SSO = "l";
const std::string CredentialPath::ACTION_OAUTH = "v";
const std::string CredentialPath::ACTION_RSA = "q";
const std::string CredentialPath::ACTION_OPAQUE = "g";

const std::string CredentialPath::TYPE_AK = "a";
const std::string CredentialPath::TYPE_STS = "t";
const std::string CredentialPath::TYPE_BEARER = "b";
const std::string CredentialPath::TYPE_ID = "d";
const std::string CredentialPath::TYPE_RSA = "y";

namespace {

bool isSourceCode(const std::string &token) {
  return token == CredentialPath::SOURCE_PARAMS ||
         token == CredentialPath::SOURCE_ENV ||
         token == CredentialPath::SOURCE_SYSTEM ||
         token == CredentialPath::SOURCE_SDK ||
         token == CredentialPath::SOURCE_CLI ||
         token == CredentialPath::SOURCE_INSTANCE ||
         token == CredentialPath::SOURCE_OIDC_FILE ||
         token == CredentialPath::SOURCE_RSA_FILE ||
         token == CredentialPath::SOURCE_URI ||
         token == CredentialPath::SOURCE_EXTERNAL ||
         token == CredentialPath::SOURCE_MATERIAL ||
         token == CredentialPath::SOURCE_UNKNOWN;
}

std::vector<std::string> splitPath(const std::string &path) {
  std::vector<std::string> tokens;
  std::string current;
  for (const char ch : path) {
    if (ch == ',') {
      tokens.push_back(current);
      current.clear();
    } else {
      current += ch;
    }
  }
  tokens.push_back(current);
  return tokens;
}

std::string joinPath(const std::vector<std::string> &tokens) {
  std::string out;
  for (const auto &token : tokens) {
    if (!out.empty()) {
      out += ",";
    }
    out += token;
  }
  return out;
}

} // namespace

std::string CredentialPath::materialSource(int explicitCount, int envCount) {
  if (envCount == 0) {
    return SOURCE_PARAMS;
  }
  if (explicitCount == 0) {
    return SOURCE_ENV;
  }
  return SOURCE_MATERIAL;
}

std::string
CredentialPath::materialTypeCode(const std::string &securityToken) {
  if (!securityToken.empty()) {
    return TYPE_STS;
  }
  return TYPE_AK;
}

std::string CredentialPath::rewriteSource(const std::string &path,
                                          const std::string &source) {
  if (path.empty()) {
    return "";
  }
  auto tokens = splitPath(path);
  if (!tokens.empty() && isSourceCode(tokens[0])) {
    tokens[0] = source;
    return joinPath(tokens);
  }
  return source + "," + path;
}

std::string CredentialPath::fromProfile(const std::string &innerPath,
                                        const std::string &source,
                                        const std::string &securityToken) {
  if (innerPath.empty()) {
    return source + "," + materialTypeCode(securityToken);
  }
  if (innerPath.compare(0, SOURCE_PARAMS.size() + 1, SOURCE_PARAMS + ",") == 0) {
    return source + innerPath.substr(SOURCE_PARAMS.size());
  }
  return innerPath;
}

std::string CredentialPath::appendAction(const std::string &path,
                                         const std::string &action,
                                         const std::string &typeCode) {
  const std::string base = path.empty() ? SOURCE_UNKNOWN : path;
  return base + "," + action + "," + typeCode;
}

} // namespace Credentials
} // namespace AlibabaCloud
