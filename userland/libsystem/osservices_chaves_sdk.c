/*
 * mOS libSystem — OSServices: as constantes de texto (NSString/CFString) que o framework exporta e que os headers públicos do
 * SDK declaram. Cada uma tem o valor que o OSServices do macOS guarda nela (lido do próprio framework, não inventado): quem
 * compara a chave por igualdade de texto, grava num plist ou monta um dicionário de opções recebe a mesma string do sistema.
 */

extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; unsigned long long flags; const char *s; unsigned long long n; } cfk_t;
#define K(var, text) static cfk_t var##_s = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; const void *var = &var##_s;

K(kCSIdentityErrorDomain, "CSIdentityErrorDomain")
K(kCSIdentityGeneratePosixName, "")
K(kWSDebugIncomingBody, "/WSDebugInBody")
K(kWSDebugIncomingHeaders, "/WSDebugInHeaders")
K(kWSDebugOutgoingBody, "/WSDebugOutBody")
K(kWSDebugOutgoingHeaders, "/WSDebugOutHeaders")
K(kWSFaultCode, "/FaultCode")
K(kWSFaultExtra, "/FaultExtra")
K(kWSFaultString, "/FaultString")
K(kWSHTTPExtraHeaders, "/WSHTTPExtraHeaders")
K(kWSHTTPFollowsRedirects, "/WSHTTPFollowsRedirects")
K(kWSHTTPMessage, "/kWSHTTPMessage")
K(kWSHTTPProxy, "/WSHTTPProxy")
K(kWSHTTPResponseMessage, "/kWSHTTPResponseMessage")
K(kWSHTTPVersion, "/WSHTTPVersion")
K(kWSMethodInvocationResult, "/Result")
K(kWSMethodInvocationResultParameterName, "/WSResultParamName")
K(kWSMethodInvocationTimeoutValue, "kWSMethodInvocationTimeoutValue")
K(kWSNetworkStreamFaultString, "/CFStreamFault")
K(kWSRecordNamespaceURI, "/WSRecordNamespaceURI")
K(kWSRecordParameterOrder, "/WSRecordParamOrder")
K(kWSRecordType, "/WSRecordType")
K(kWSSOAP1999Protocol, "SOAP-1999")
K(kWSSOAP2001Protocol, "SOAP-2001")
K(kWSSOAPBodyEncodingStyle, "/WSSOAPBodyEncodingStyle")
K(kWSSOAPMessageHeaders, "/WSHTTPMessageHeaders")
K(kWSSOAPMethodNamespaceURI, "/WSSOAPMethodNamespaceURI")
K(kWSSOAPStyleDoc, "doc")
K(kWSSOAPStyleRPC, "rpc")
K(kWSStreamErrorDomain, "domain")
K(kWSStreamErrorError, "error")
K(kWSStreamErrorMessage, "msg")
K(kWSXMLRPCProtocol, "XML-RPC")
