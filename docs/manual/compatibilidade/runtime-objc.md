# O runtime Objective-C

O runtime ObjC do mOS é uma implementação própria em C, compatível com o ABI 2 da Apple no x86_64 (o arm64 usa o mesmo código pelo libSystem arm64). Ele lê as seções `__objc_*` que o carregador encontra nas imagens, registra seletores, realiza classes e categorias, e atende `objc_msgSend`. Os frameworks escritos em ObjC por cima dele (Foundation, AppKit...) estão em [../frameworks/](../frameworks/).

| Arquivo | Conteúdo |
|---|---|
| [objc.c](../../../userland/libsystem/objc.c) | Seletores, classes, realização, categorias, memória, weak, blocos, `cx_objc_boot` |
| [objc_msg.S](../../../userland/libsystem/objc_msg.S) | `objc_msgSend`, `_stret`, `_super2` etc. em assembly |
| [objcrt.c](../../../userland/libsystem/objcrt.c) | API pública do runtime (`class_*`, `method_*`, `objc_*`), trampolins de `imp_implementationWithBlock` |
| [objc_forward.c](../../../userland/libsystem/objc_forward.c) | `_objc_msgForward`, `forwardInvocation:` |
| [objc_exc.c](../../../userland/libsystem/objc_exc.c) | `@throw`, `@try`, `@catch`, `@finally` |
| [objc.h](../../../userland/libsystem/objc.h) | `cx_class_t`, `cx_rw_t`, macros de definição de classe |

## Como as classes entram

**Classes do libSystem.** São variáveis globais `cx_class_t` exportadas com o nome do ABI:

```c
cx_class_t NSFoo_c __asm__("OBJC_CLASS_$_NSFoo");
cx_class_t NSFoo_m __asm__("OBJC_METACLASS_$_NSFoo");
```

`cx_objc_boot` ([objc.c](../../../userland/libsystem/objc.c)) as preenche na partida, chamando `cx_define_class` (379 chamadas em 13/12/2026) numa ordem que respeita as superclasses. Em seguida registra as classes das imagens do app.

**Classes do app.** O carregador passa uma lista `{endereço, tamanho, tipo}` das seções ObjC de todas as imagens (até 128 no total, 24 por imagem). `cx_objc_init_image` percorre a lista em cinco passadas:

| Passada | O que faz | Seções |
|---|---|---|
| 0 | literais constantes do Xcode 15+ (`__objc_dictobj` etc.), CFStrings (UTF-16 vira UTF-8), protocolos | `__cfstring`, `__objc_protolist`, `__objc_protorefs` |
| 1 | registra os seletores | `__objc_selrefs` |
| 2 | realiza as classes; uma classe Swift que precisa de inicialização fica para o primeiro uso | `__objc_classlist` |
| 3 | protocolos de categoria e anexo das categorias | `__objc_catlist`, `__objc_catlist2` |
| 4 | chama `+load` das classes | `__objc_nlclslist` |

Depois, `flush_caches`. Um `dlopen` posterior roda o mesmo caminho para a imagem nova.

`__objc_classrefs` e `__objc_superrefs` são passadas ao runtime mas não precisam de trabalho: os binds do carregador já gravaram os endereços. `__objc_nlcatlist` é ignorada, e é por isso que o `+load` de categoria não roda.

## Layout e despacho

- Classe: `{isa, superclass, cache, vtable, data}`. O campo de vtable guarda o `cx_rw_t` do mOS (marcado com `RW_MAGIC`); `data` aponta para o `class_ro_t` do compilador. Listas de métodos normais e relativas e ivars não-frágeis são suportadas.
- `isa` é ponteiro puro. **Não há tagged pointers** (`objc_debug_taggedpointer_mask` = 0). Código que fabrica tagged pointers por conta própria não funciona.
- `objc_msgSend` (assembly) salva os registradores de argumento, chama `cx_msg_lookup` em C, que consulta um cache por classe, e salta para o IMP com os argumentos intactos. O cache não tem trava, e qualquer mudança de método faz `flush_caches` global.
- Seletor sem implementação: tenta `resolveInstanceMethod:`/`resolveClassMethod:`, depois o encaminhamento (`forwardingTargetForSelector:`, `methodSignatureForSelector:` + `forwardInvocation:`). Se nada resolve, cai em `missing_imp`, que imprime **uma vez por seletor** e devolve nil:
  ```
  objc[mOS]: -[NSView foo:] ainda não implementado no mOS (devolvendo nil)
  ```
  O mOS não chama `doesNotRecognizeSelector:` nem lança `NSInvalidArgumentException` nesse caso. Isso deixa o app seguir, mas também esconde erros.
- `_objc_msgForward` é real. `_objc_msgForward_stret` é stub.

## Memória

- Cada objeto alocado pelo runtime tem um cabeçalho de 16 bytes antes dele: `{magic, contagem}`.
- `retain`/`release` atômicos. ARC: `objc_storeStrong`, `objc_retainAutoreleasedReturnValue`, `objc_autoreleaseReturnValue` etc. existem, **sem a otimização de retorno** (o `autorelease` sempre acontece).
- Autorelease pool por thread, no slot TSD 104.
- Referências weak: uma tabela global de `{local, objeto}`, zerada no `dealloc`.

## Recursos da linguagem

| Recurso | Estado |
|---|---|
| Categorias, protocolos, ivars, propriedades | implementado |
| Objetos associados (`objc_setAssociatedObject`) | implementado |
| `imp_implementationWithBlock` | implementado, pool de 4096 trampolins (`CX_TRAMP_N` em `objcrt.c`) |
| Classes criadas em tempo de execução (`objc_allocateClassPair`, `class_addMethod`, `class_addIvar`) | implementado; `objc_registerClassPair` não faz nada (a classe já vale antes) |
| `+load` de classe | chamado na passada 4 |
| `+load` de categoria | **não é chamado** |
| `+initialize` | chamado uma vez, na primeira mensagem, **só se a própria classe o define**: não é herdado e não inicializa a superclasse antes |
| `@synchronized` (`objc_sync_enter`/`exit`) | **stub: devolve 0 sem travar** (`objc.c`). Código que depende dele para exclusão mútua tem condição de corrida |
| Mutação durante `for...in` | `objc_enumerationMutation` imprime e aborta |
| KVC | implementado, sem `valueForUndefinedKey:` |
| KVO | troca o setter da classe; não faz isa-swizzle para uma subclasse dinâmica |
| Blocos (`_Block_copy`, `_Block_release`, `_NSConcreteStackBlock`...) | implementado em `objc.c`; veja [dispatch-e-blocos.md](dispatch-e-blocos.md) |

## Exceções

[objc_exc.c](../../../userland/libsystem/objc_exc.c) segue o desenho do `objc-exception.mm` da Apple: uma exceção ObjC é uma exceção C++ cujo objeto é `{id, typeinfo ObjC}`.

- `objc_exception_throw` usa `__cxa_allocate_exception` e `__cxa_throw` da **libc++abi do disco** (`/usr/lib/libc++.1.dylib`), achados por `dlopen`.
- `__objc_personality_v0` é o `__gxx_personality_v0` da libc++abi.
- O typeinfo ObjC (`OBJC_EHTYPE_$_Classe`) casa pela hierarquia de classes. Uma exceção C++ nunca casa com um `@catch` ObjC; uma ObjC só casa com `catch (...)` no C++.
- Exceção não pega: o handler imprime nome e motivo, chama o `NSSetUncaughtExceptionHandler` e aborta.
- **Sem a libc++ no disco** (a imagem mínima de teste, por exemplo), o `@throw` imprime e aborta no próprio lançamento.

## Testado onde

| Teste | Onde | Resultado registrado |
|---|---|---|
| `tests-objcrt` | `machotest` | 25/25 ([../../swift-objc-runtime.md](../../swift-objc-runtime.md), 7/11/2026) |
| `tests-swiftobjc` (ponte Swift ↔ ObjC) | `machotest` | 23/23 (mesmo doc) |
| `tests-a64libsys` (inclui `@try/@catch/@finally`) | VM, arm64 | 36/36 ([../../tradutor-arm64.md](../../tradutor-arm64.md)) |
| `tools/objc_eh_hosttest.c` (casamento de `@catch` e caminho sem libc++) | host | |
| `objcrt_hosttest` | host | 12 checagens, sem placar registrado |
| `darwinobjcteste` | QEMU, imagem mínima | **falha**: a imagem mínima não tem a libc++abi ([commit 8691006d](../../lacunas-rodada-2026-11-22.md)) |

## O que não existe ou é parcial

- Tagged pointers; isa não-pointer.
- `@synchronized` com exclusão mútua.
- `doesNotRecognizeSelector:` e a exceção de seletor desconhecido.
- `+load` de categoria; `+initialize` herdado.
- Otimização de retorno do ARC.
- `_objc_msgForward_stret` real.
- KVO por isa-swizzle; `valueForUndefinedKey:`.
