// mOS — só a interface que o WebKit.swift precisa do Network para compilar: o ProxyConfiguration, com o nome de
// módulo Network, para o nome mangled ser o da Apple (7Network18ProxyConfigurationV). Vira só um .swiftmodule
// temporário (build-frameworks-objc.sh, pasta iface/); nada daqui é ligado.
public struct ProxyConfiguration {}
