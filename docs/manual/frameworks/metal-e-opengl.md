# Metal, OpenGL e computação na CPU

O mOS não usa a GPU para desenhar nem para calcular. O `Metal.framework`, o `OpenGL.framework` (com CGL, NSOpenGL e GLU), o Accelerate e o que o Vision e o CoreML precisam são código C do libSystem que roda na CPU do processo do app. Um app que pede `MTLCreateSystemDefaultDevice()` recebe o device `"mOS Software GPU"`. Os shaders dele passam por um compilador de MSL próprio e rodam num interpretador. Um app OpenGL recebe o renderizador `"mOS Software Renderer"`, e o GLSL dele roda no mesmo interpretador.

Há também um caminho para a GPU de verdade: a syscall `SYS_GPU`, um tradutor de MSL para SPIR-V, um montador e um compilador para a ISA da AMD (GFX9). Esse caminho ainda **não executa shader de app em GPU nenhuma**. A seção [Caminho para a GPU](#caminho-para-a-gpu-sys_gpu-spir-v-e-amd) diz o que existe.

Carregador Mach-O, libSystem como binário e runtimes ObjC/Swift: [../compatibilidade/README.md](../compatibilidade/README.md). Composição das janelas e `CALayer`: [appkit-e-janelas.md](appkit-e-janelas.md). CoreGraphics, CoreImage e ImageIO: [graficos-coregraphics-coretext.md](graficos-coregraphics-coretext.md). Vídeo, CoreVideo como fonte de quadros e VideoToolbox: [midia.md](midia.md).

## Resumo do estado

Os testes de host da tabela foram **reexecutados para este manual em 2026-12-13** no Mac (arm64, Apple clang 21, `main` em `fed955d2`), com os comandos da seção [Testes](#testes). "Não reexecutado" quer dizer que o número vem de um doc antigo.

| Framework | Onde está | Estado | Teste |
|---|---|---|---|
| Metal (API, render, compute, blit) | `metal.c`, `metalexec.c`, `mtltex.c` | Implementado na CPU | `metal_msaa_host` 18/18 (host, 2026-12-13). `MetalTest` 14/14 no QEMU em 7 nov. (não reexecutado) |
| MSL do fonte | `mtlshader.c`, `mtlexec.c` | Implementado, com lacunas (templates, métodos em struct, derivadas = 0) | Coberto pelo `gl_host` e pelo `metal_msaa_host` |
| `.metallib` (AIR) | `mtlair.c`, `mtlair_*.inc` | 17 opcodes baixados, conferidos só contra bitcode do clang | `airlower_test` "0 falhas" (doc, não reexecutado: não compila no macOS) |
| ICB, argument encoders, binary archives | `metal_icb.c`, `metal_argenc.c`, `metal_archive.c` | Implementado em commit "WIP ... (esperando testes)" de 2026-11-16 | Nenhum |
| Raytracing, captura, contadores, encoders paralelos | `metal.c` | Stub: descritores existem, o device devolve `NO`/`nil` | — |
| OpenGL 2.1 compat / 4.1 core | `gl_*.c` | Implementado na CPU, 1203 comandos exportados | `gl_host` 203/203 (host, 2026-12-13) |
| CGL / NSOpenGL | `appkit_nsopengl.c` | Implementado. O Chromium/Electron recebe `kCGLBadPixelFormat` de propósito | `nsopengl_host` "0 falhas" (doc, não reexecutado) |
| GLU | `glu_mos.c`, `services_corpus.c` | Implementado: matrizes, quádricas, tesselador. A regra de winding é guardada e não aplicada | `glu_mos` 8/8 (host, 2026-12-13) |
| Accelerate (vDSP, vImage, vForce, BLAS, LAPACK, vBigNum) | `accelerate_*.c`, `vscode_media.c` | Implementado em C, parcial (o que o corpus pediu) | 5 testes de host verdes em 2026-12-13 (ver [Testes](#testes)) |
| BNNS | `bnns_matmul.c` | Só `BroadcastMatMul` em float32 | `bnns: ok` (host, 2026-12-13) |
| CoreML | `coreml.c`, `vscode_fwclasses.c` | Só `MLDictionaryFeatureProvider`. `MLModel` é classe vazia, não há inferência | `coremltest` 15/15 (host, 2026-12-13) |
| Vision | `vision.c`, `vision_more.c`, `vision_core2.c` | Algoritmos sem modelo (QR, códigos de barras, retângulos, contornos...). Rosto, texto e classificação terminam sem resultados | `vision_core2: ok` (host, 2026-12-13) |
| Metal → GPU AMD | `amdcc.c`, `amdisa.c`, `amdws.c` | Compilador, montador e driver de usuário existem e são testados no host. O `metal.c` não chama nenhum deles | `amdcc` 12/12, `amdisa` 19/19, `amdws` 18/18 (host, 2026-12-13) |

Nenhum dos testes acima mostra um app de terceiros desenhando com Metal ou OpenGL no mOS. O único registro em VM é o `MetalTest` e os samples do próprio repositório (`Triangulo`, `Camadas`) no QEMU em 7 nov. ([metal.md](../../metal.md)).

## Visão geral

```mermaid
flowchart LR
    subgraph app["Processo do app (ring 3)"]
        A1["App Metal<br/>(MTLDevice, MTKView)"]
        A2["App OpenGL<br/>(NSOpenGLView, CGL)"]
        M["metal.c<br/>encoders, command buffer"]
        G["gl_ctx.c, gl_raster.c, gl_ffp.c<br/>estado e rasterizador do GL"]
        SH["mtlshader.c<br/>compilador de MSL<br/>(e modo GLSL)"]
        AIR["mtlair.c<br/>.metallib → árvore"]
        EX["mtlexec.c<br/>interpretador"]
        MX["metalexec.c<br/>rasterizador, compute, blit"]
        TX["mtltex.c<br/>formatos e amostragem"]
        IOS["iosurface.c<br/>IOSurface BGRA"]
        QC["quartzcore.c<br/>CALayer contents"]
    end
    K["kernel: compositor<br/>e window server"]
    A1 --> M
    A2 --> G
    M --> SH
    M --> AIR
    G --> SH
    SH --> EX
    AIR --> EX
    M --> MX
    MX --> EX
    MX --> TX
    G --> TX
    G --> EX
    MX --> IOS
    G --> IOS
    IOS --> QC
    QC --> K
```

As duas APIs dividem três peças: o compilador ([mtlshader.c](../../../userland/libsystem/mtlshader.c)), o interpretador ([mtlexec.c](../../../userland/libsystem/mtlexec.c)) e os formatos de pixel com a amostragem ([mtltex.c](../../../userland/libsystem/mtltex.c)). Uma correção numa delas vale para o Metal e para o OpenGL. Por isso o `gl_host` compila `mtlshader.c` e `mtlexec.c` junto.

## Metal

### Arquivos

| Arquivo | Papel |
|---|---|
| [metal.c](../../../userland/libsystem/metal.c) | A API ObjC: device, buffers, texturas, samplers, bibliotecas, pipelines, heaps, fences, eventos, fila, command buffers, os encoders de render/compute/blit, todos os descritores, `CAMetalLayer`, `MTKView`, `MTKTextureLoader`, um pedaço do MPS. Lê `MOS_METAL` e consulta a ABI de GPU no boot |
| [metalexec.c](../../../userland/libsystem/metalexec.c) | Executa os comandos gravados: rasterizador, compute, blit e MSAA |
| [mtltex.c](../../../userland/libsystem/mtltex.c) | Formatos de pixel, amostragem, swizzle, cor de borda, posições de amostra (`mx_sample_pos`), resolve |
| [mtlshader.c](../../../userland/libsystem/mtlshader.c), [mtlshader.h](../../../userland/libsystem/mtlshader.h) | Compilador de MSL: pré-processador, lexer, parser com tipos, layout de memória do Metal, modo GLSL |
| [mtlexec.c](../../../userland/libsystem/mtlexec.c) | Interpretador da árvore. Fibras (troca de contexto em assembly x86_64 e arm64) para `threadgroup_barrier` |
| [mtlair.c](../../../userland/libsystem/mtlair.c), `mtlair_bc.inc`, `mtlair_mod.inc`, `mtlair_lower.inc`, `mtlair_emit.inc` | Leitor do contêiner MTLB e do bitcode LLVM, e o lowering para a árvore do interpretador |
| [metal_icb.c](../../../userland/libsystem/metal_icb.c), [metal_argenc.c](../../../userland/libsystem/metal_argenc.c), [metal_archive.c](../../../userland/libsystem/metal_archive.c) | Indirect command buffers, argument encoders e binary archives (sem teste) |
| [metal_gate.c](../../../userland/libsystem/metal_gate.c) | Decide quais processos do Chromium/Electron recebem o device |
| [mtl_didmodify.c](../../../userland/libsystem/mtl_didmodify.c) | Corpo de dois métodos do overlay Swift do Metal (`didModifyRange(_:)`, `setVertexBuffers(_:offsets:range:)`) |
| [mslspirv.c](../../../userland/libsystem/mslspirv.c), [gpucall.c](../../../userland/libsystem/gpucall.c) | Subconjunto de MSL para SPIR-V e o cliente da syscall `SYS_GPU` |
| `metalint.h`, `mtlint.h` | Estruturas internas (objetos do Metal; árvore e tipos do MSL) |
| [userland/sdk/include/Metal](../../../userland/sdk/include/Metal), `MetalKit`, `QuartzCore` | Headers do SDK do mOS, um subconjunto escrito no projeto |
| [userland/tests-metal/main.c](../../../userland/tests-metal/main.c) | Teste de ponta a ponta `MetalTest` (14 verificações) |
| [userland/samples/Triangulo](../../../userland/samples/Triangulo) | Sample com `MTKView`, shaders em `Resources/Shaders.metal` |

O `cx_metal_init` registra as classes. Ele roda no boot do runtime ObjC (chamado pelo `cx_corevideo_init`, no fim do `cx_quartzcore_init`). Um executável C puro, sem metadados de ObjC, não passa por esse boot, então o `MTLCreateSystemDefaultDevice` dispara o boot se ainda não houve (`metal_boot` em `metal.c`).

### Do command buffer à tela

```mermaid
sequenceDiagram
    participant App
    participant Enc as Encoder (metal.c)
    participant CB as MTLCommandBuffer
    participant Exec as metalexec.c + mtlexec.c
    participant Layer as CAMetalLayer
    participant QC as quartzcore.c
    App->>Layer: nextDrawable
    Layer-->>App: textura sobre IOSurface BGRA (pool)
    App->>Enc: setRenderPipelineState, setVertexBuffer, draw...
    Enc->>CB: grava comando + cópia do estado
    App->>CB: presentDrawable, commit
    CB->>Exec: executa em ordem (lock global gpu_lock)
    Exec->>Exec: vertex shader, recorte, raster, fragment shader, blend
    CB->>Layer: present
    Layer->>QC: IOSurface vira contents do layer
    QC->>QC: desenha a árvore de layers na janela
    CB-->>App: completed handlers
```

- **Gravação.** Os encoders gravam cada draw ou dispatch com uma cópia do estado que mudou (pipeline, buffers com offset, `setBytes` copiados, texturas, samplers, viewport, scissor, culling, depth/stencil). Os objetos usados ficam retidos até o fim.
- **Execução.** O `-commit` executa tudo na hora, em ordem, com um lock global (`gpu_lock` em `metal.c`). Depois roda os scheduled handlers, apresenta os drawables e roda os completed handlers. `waitUntilCompleted` volta na hora, a não ser que o lote tenha ido para a ABI de GPU com fence (ver abaixo).
- **Apresentação.** `nextDrawable` devolve uma textura sobre um IOSurface BGRA. O `-present` põe o IOSurface como `contents` do layer. Formatos que não são BGRA8 são convertidos no present. O caminho do layer até o window server do kernel está em [appkit-e-janelas.md](appkit-e-janelas.md).

![Triângulo do sample Triangulo, com MTKView](../../img-metal-triangulo.png)

A imagem saiu do harness `machotest` no Windows (`MACHOTEST_DUMP=<arquivo.bmp>`), segundo [metal.md](../../metal.md).

### O que o render, o compute e o blit fazem

A lista completa está em [metal.md](../../metal.md). Ela confere com o código nestes pontos, verificados agora:

- **Render.** `[[stage_in]]` montado do `MTLVertexDescriptor`, draws indexados e indiretos, instâncias, recorte em 0 ≤ z ≤ w, triângulos, linhas e pontos, regra top-left, interpolação com correção de perspectiva, depth e stencil completos, até 8 color attachments com blending.
- **MSAA de verdade** desde 2026-11-16 (`8d15e6e2`, PR #496): texturas com `sampleCount` 2/4/8 guardam N amostras (`samples` em `metalexec.c`), há raster por amostra, `[[sample_id]]`, `[[sample_mask]]`, alfa para cobertura e resolve de cor e de profundidade. Teste: `metal_msaa_host` 18/18.
- **Compute.** `dispatchThreadgroups`, `dispatchThreads`, indireto, threadgroup memory. Um kernel com `threadgroup_barrier` roda cada thread numa fibra com pilha de 96 KiB (`FIBER_STACK` em `mtlexec.c`). O pipeline com barreira anuncia `maxTotalThreadsPerThreadgroup` = 256, e sem barreira 1024 (`metal.c`, linha do `p->maxthreads`).
- **Simdgroup de uma thread só.** `[[threads_per_simdgroup]]` vale 1 e `simd_sum` devolve o próprio valor (`mtlexec.c`). Mas `threadExecutionWidth` do pipeline devolve 32 (`cp_width` em `metal.c`). Um app que calcula o tamanho do grupo pelo `threadExecutionWidth` e confia em operações de simdgroup vai ter resultado errado.
- **Derivadas.** No Metal, `dfdx`/`dfdy`/`fwidth` devolvem 0: o contexto de derivadas (`ctx->deriv`) só é montado pelo rasterizador do OpenGL. No OpenGL elas funcionam por reexecução do fragmento nos vizinhos.
- **Blit.** Cópias buffer/textura em todas as combinações, `fillBuffer`, `generateMipmapsForTexture`.

### Shaders: MSL do fonte

`newLibraryWithSource:` compila o texto. `newDefaultLibrary` lê o `resourcePath` do bundle (`lib_from_dir` em `metal.c`):

1. se houver arquivos `.metal`, concatena todos e compila do fonte;
2. se não houver `.metal` mas houver `.metallib` (até 8), baixa cada um pelo AIR;
3. se nada servir, devolve `nil` com `NSError` no `MTLLibraryErrorDomain`.

O compilador aceita structs com o layout do Metal (float3 com 16 bytes, packed_float3 com 12), enum, namespace, `#define`, `#if`, `#include` dos `.metal` do bundle, vetores, matrizes, `array<T,N>`, ponteiros device/constant/threadgroup/thread, atomics, texturas 1D/2D/3D/cube/array/depth, `constexpr sampler`, sobrecarga e recursão. Fica de fora, com erro de compilação: templates (`"templates não são suportados"` em `mtlshader.c`), lambdas, métodos em struct, mesh/tile shaders e raytracing. Function constants são reconhecidas pelo atributo e ficam com o valor padrão.

### `.metallib` (AIR)

Muitos apps trazem só o `default.metallib`, que é bitcode LLVM (AIR) num contêiner `MTLB`. O mOS lê esse bitcode e o converte para a mesma árvore que o compilador de MSL produz.

```mermaid
flowchart LR
    F["default.metallib<br/>(contêiner MTLB)"] --> C["mtlair.c<br/>cabeçalho e lista de funções"]
    C --> B["mtlair_bc.inc + mtlair_mod.inc<br/>bitstream LLVM, tipos,<br/>metadados air.*, SSA"]
    B --> L["mtlair_lower.inc + mtlair_emit.inc<br/>17 opcodes + intrínsecos air.*/llvm.*"]
    L -->|cabe| T["árvore do interpretador<br/>(mtlint.h)"]
    L -->|não cabe| O["função omitida<br/>newFunctionWithName: = nil"]
    T --> E["mtlexec.c"]
```

- **Os 17 opcodes** do `FUNCTION_BLOCK` (BINOP, CALL, EXTRACTELT, INSERTELT, GEP, BR, PHI, RET, LOAD, SHUFFLEVEC, CMP2, CAST, EXTRACTVAL, STORE, VSELECT, INSERTVAL, ALLOCA) são o conjunto medido nos 14 `.metallib` do WhatsApp com o `tools/airdump.c` ([metallib-air.md](../../metallib-air.md)). Esses arquivos não estão neste checkout. O lowering entrou em 2026-11-10 (`1329fa58`).
- **O que foi conferido.** O [tools/airlower_test.c](../../../tools/airlower_test.c) gera bitcode com o clang do host (`-emit-llvm`), baixa esse bitcode e compara com o mesmo cálculo compilado do fonte MSL. O doc registra 0 falhas em 7 casos (desvio, laço com PHI, dois ponteiros sem bind, função `double` omitida, shuffles, structs agregados, `icmp` vetorial). **Não houve conferência contra um `.metallib` de app**, nem na VM. Este manual não conseguiu reexecutar o teste: no macOS o `typedef off_t` de `userland/libsystem/sys.h` colide com o do SDK.
- **Falha honesta.** Uma função que não baixa (`double`, atômicos, `fcmp` não ordenado, pack/unpack, `icmp` vetorial sem sinal) some da biblioteca. Se nenhuma baixar, `newLibraryWithData:` devolve erro com o motivo (`lib_from_bytes` em `metal.c`). Não há caminho que finja ter executado.
- **Binds.** Sem metadado `air.kernel` nem bind explícito, `thread_position_in_grid` fica 0. O README da raiz registra a mesma limitação.

### Objetos sem teste e stubs

| O quê | Estado no código | Evidência |
|---|---|---|
| `MTLIndirectCommandBuffer` | Implementado: grava até `maxCommandCount` comandos e os repete pela API do encoder em `executeCommandsInBuffer:` | Nenhum teste. Commit `8f075f8b` (2026-11-16), "WIP ... (esperando testes)" |
| `MTLArgumentEncoder` | Implementado: layout pela struct do `[[buffer(n)]]` com `[[id(n)]]` ou pelos `MTLArgumentDescriptor`. Ponteiro, textura e sampler ocupam 8 bytes no buffer | Nenhum teste. Mesmo commit |
| `MTLBinaryArchive` | Guarda nomes de função e tipo de pipeline num formato próprio (`MOSMTLBA1`). Os pipelines continuam compilados na hora. Arquivo de outro formato dá `MTLBinaryArchiveErrorInvalidFile` | Nenhum teste. Mesmo commit |
| Raytracing | Todos os descritores existem (para o Blender carregar). `supportsRaytracing` = NO, `accelerationStructureCommandEncoder` = nil | Leitura do código |
| `MTLCaptureManager` | `startCaptureWithDescriptor:error:` devolve NO com erro "captura de GPU não existe" | Leitura do código |
| Contadores, rasterization rate maps, dynamic libraries, encoder paralelo, resource state encoder | `ret_nil` / `ret_no` em `metal.c` | Leitura do código |

Os registros `ret_nil` de ICB, argument encoder e binary archive ainda aparecem em `metal.c`, mas `cx_metal_init` chama `mtl_icb_register`, `mtl_argenc_register` e `mtl_archive_register` no fim e troca esses métodos pelos de verdade. Quem lê só a tabela de métodos do device tira a conclusão errada.

### Chromium e Electron

O processo principal do Chromium compõe por software e **não recebe device**. O helper de GPU (`--type=gpu` ou `"Helper (GPU)"` no caminho da imagem) **recebe**: sem ele o helper tentava ANGLE/Metal, OpenGL e SwiftShader, falhava e o Chromium o recriava em laço ([metal_gate.c](../../../userland/libsystem/metal_gate.c), 2026-11-10, `f37f7de9`). Renderer e utility continuam sem device. `MOS_METAL=1` força o device para todos e `MOS_METAL=0` desliga para todos. A CGL recusa o pixel format nesses processos (ver OpenGL).

### MetalKit, CoreVideo e MPS

- **`MTKView`** usa `CAMetalLayer` como backing layer, cria depth/stencil e MSAA sob demanda e chama o delegate por um `NSTimer` em `preferredFramesPerSecond`. **`MTKTextureLoader`** carrega PNG/JPEG/GIF/BMP pela decodificação do sistema.
- **`CVMetalTextureCache`** cria a textura sobre o IOSurface do `CVPixelBuffer` ([corevideo.c](../../../userland/libsystem/corevideo.c)). **`CVOpenGLTextureCache`** converte o `CVPixelBuffer` (BGRA, ARGB, RGBA, `420v`, `420f`, `2vuy`, `yuvs`) para uma textura `GL_TEXTURE_RECTANGLE`.
- **MetalPerformanceShaders**: só `MPSSupportsMTLDevice`, `MPSImageBilinearScale` e `MPSImageLanczosScale` (`mps_register` em `metal.c`). Nada de MPSGraph nem das camadas de rede neural (`MetalPerformanceShadersGraph` 0 de 426 nomes em [compat-cobertura.md](../../compat-cobertura.md), 2026-12-13).

### IOSurface na medida do Metal

[iosurface.c](../../../userland/libsystem/iosurface.c) dá o objeto `IOSurface` com bloco de pixels mapeado, ID global (`IOSurfaceGetID`/`IOSurfaceLookup`), porta Mach entre processos (`IOSurfaceCreateMachPort`/`IOSurfaceLookupFromMachPort`, sobre `mach_make_memory_entry_64`) e a variante XPC (`IOSurfaceCreateXPCObject`). Para o Metal, importam duas coisas:

- o drawable do `CAMetalLayer` é um IOSurface BGRA, e o `quartzcore.c` é avisado a cada `IOSurfaceUnlock` de escrita para redesenhar;
- quando a ABI anuncia `MOS_GPU_CAP_IOSURF`, um IOSurface BGRA de um plano é criado sobre um BO da ABI de GPU, e `IOSurfaceGetID` é o id da ABI. O kernel anuncia esse cap sempre (`kernel/dev/gpu_abi.c`).

## Caminho para a GPU: `SYS_GPU`, SPIR-V e AMD

Esta parte separa o que é contrato, o que é escrito e testado no host e o que nunca rodou.

```mermaid
flowchart TD
    M["metal.c: -commit de compute"] --> S{"kernel coube no<br/>subconjunto do mslspirv.c?"}
    S -->|sim| SP["SPIR-V no BO"]
    S -->|não| Z["4 bytes no BO"]
    SP --> L["lote da revisão 2<br/>(BIND, SHADER, DISPATCH)"]
    Z --> L
    L --> SYS["SYS_GPU 62<br/>MOS_GPU_SUBMIT"]
    SYS --> K{"caps do kernel"}
    K -->|VIRGL / VENUS| V["virtio-gpu executa<br/>(interpretador não repete)"]
    K -->|sem 3D| F["kernel valida e sinaliza a fence"]
    F --> I["mtlexec.c executa o kernel na CPU"]
```

- **A syscall.** `SYS_GPU` = 62 ([kernel/include/syscall.h](../../../kernel/include/syscall.h)), tipos em [kernel/include/mos_gpu.h](../../../kernel/include/mos_gpu.h), que hoje define `MOS_GPU_ABI 3u`. O contrato está em [gpu-abi.md](../../gpu-abi.md) e o que o Metal usa em [metal-gpu-needs.md](../../metal-gpu-needs.md).
- **O lote de compute.** Cada dispatch de um `MTLComputeCommandEncoder` vira um lote com até 5 buffers e vai por `MOS_GPU_SUBMIT` ([gpucall.c](../../../userland/libsystem/gpucall.c), 2026-11-10). Textura, sampler e threadgroup memory não entram no lote.
- **SPIR-V.** [mslspirv.c](../../../userland/libsystem/mslspirv.c) traduz só kernels com ponteiros `device float`/`uint`, `[[thread_position_in_grid]]`, aritmética escalar, `if/else` e locais escalares, com `LocalSize` 1×1×1. O próprio cabeçalho diz que esse SPIR-V ainda não é embrulhado no formato que virgl ou venus esperam.
- **Na prática.** O `tools/qemu-mac.sh` sobe a VM com `-vga std`, sem virtio-gpu 3D. Então o kernel só valida o lote e sinaliza a fence, e **o resultado sempre vem do interpretador na CPU**. O `run.ps1 -Vga virtio` liga um `virtio-vga`, mas nenhum registro mostra virgl ou venus executando um lote do Metal.
- **Teste.** `tools/host-metal-gpu.c` desvia `SYS_GPU` para o `gpu_syscall` do kernel compilado no host e confere o cap de IOSurface, o bind do drawable, o SPIR-V de um kernel de exemplo e os bytes do lote. Resultado: `host-metal-gpu ok` (host, 2026-12-13). Sem QEMU e sem GPU.

### O que é real na AMD

O alvo é a APU Raven/Picasso (GFX9) do PC do Thiago. O driver do kernel está em `kernel/dev/amdgpu/`, e o estado fase a fase em [gpu-amd.md](../../gpu-amd.md) e no manual de drivers ([../drivers/README.md](../drivers/README.md)). O mesmo doc diz: "Nada aqui foi executado no hardware pelo mOS ainda". Os registradores "do hardware vivo" que os testes conferem foram lidos no Linux, pelo debugfs do amdgpu.

No userland há três peças, todas de 2026-11-16:

| Arquivo | O que é | Teste (host, 2026-12-13) | Ligado ao Metal? |
|---|---|---|---|
| [amdisa.c](../../../userland/libsystem/amdisa.c) | Montador da ISA GCN/GFX9 pelos campos do manual público da ISA Vega | `amdisa: 19/19 ok` (palavras de instruções conhecidas) | Não |
| [amdcc.c](../../../userland/libsystem/amdcc.c) | Compilador de kernels de compute da árvore do MSL para GFX9: lanes por VGPR, divergência por máscara de EXEC, buffers, laços, `threadgroup_barrier`. Divisão inteira, `break`/`continue`, atomics, threadgroup memory e texturas não compilam | `amdcc: 12/12 ok`, rodando o código gerado num **emulador de wave de 64 lanes escrito no próprio teste** | Não |
| [amdws.c](../../../userland/libsystem/amdws.c) | Driver de usuário sobre a ABI revisão 3: contexto `MOS_GPU_CTX_AMD`, BOs com VA, PM4 tipo 3 só com os pacotes que o validador do kernel aceita (`kernel/dev/amdgpu/pm4check.c`) | `amdws: 18/18 ok`, com o validador do kernel no lugar da GPU | Não |

Nenhum arquivo de `userland/libsystem` fora desses três chama `amdcc_compile` ou `amdws_open`. O `metal.c` não usa nenhum deles. Hoje, **nenhum shader de app roda numa GPU AMD**: o compilador não foi ligado ao `-commit`, e o driver do kernel nunca foi executado no hardware. `amdisa_host` e `amdws_host` rodam no `tools/build.sh`. O `amdcc_host` não roda.

## OpenGL

O renderizador entrega o mesmo que o renderizador genérico do macOS: **2.1 compatibility** (padrão) e **4.1 core** (`kCGLPFAOpenGLProfile` com `kCGLOGLPVersion_3_2_Core` ou `GL4_Core`). `glGetString` devolve `GL_VENDOR` "mOS", `GL_RENDERER` "mOS Software Renderer", `GL_VERSION` "2.1 mOS-1.0" ou "4.1 mOS-1.0" e GLSL "1.20" ou "4.10" (`gl_ctx.c`). Todo o código é de 2026-11-15 a 2026-11-16 (frente 14, [opengl-metal-ca-plano.md](../../opengl-metal-ca-plano.md)).

### Arquivos

| Arquivo | Papel |
|---|---|
| `gl_int.h`, [gl_enum.h](../../../userland/libsystem/gl_enum.h), [gl_proto.h](../../../userland/libsystem/gl_proto.h) | Estado interno. Constantes e protótipos gerados do `gl.xml` da Khronos por [tools/gl_gen.py](../../../tools/gl_gen.py) |
| [gl_ctx.c](../../../userland/libsystem/gl_ctx.c) | Contexto, nomes, erros, `glGet*`, `glGetString`, extensões |
| [gl_buf.c](../../../userland/libsystem/gl_buf.c) | Buffers, VAOs (inclusive APPLE), atributos |
| [gl_tex.c](../../../userland/libsystem/gl_tex.c) | Texturas de todos os alvos e formatos do 4.1 e do compat, S3TC, RGTC, samplers, `CGLTexImageIOSurface2D` |
| [gl_fbo.c](../../../userland/libsystem/gl_fbo.c) | FBOs, renderbuffers, `glReadPixels`, `glBlitFramebuffer` |
| [gl_raster.c](../../../userland/libsystem/gl_raster.c) | O pipeline: montagem de primitivas, recorte, raster, testes, blending, MSAA, transform feedback |
| [gl_tess.c](../../../userland/libsystem/gl_tess.c) | Gerador de tesselação do GL 4.0 |
| [gl_ffp.c](../../../userland/libsystem/gl_ffp.c) | Fixed function: matrizes, `glBegin/glEnd`, luz, texenv, fog, listas de exibição |
| [gl_glsl.c](../../../userland/libsystem/gl_glsl.c), [gl_glsl_tr.c](../../../userland/libsystem/gl_glsl_tr.c), [gl_glsl_pre.c](../../../userland/libsystem/gl_glsl_pre.c) | GLSL 1.10–4.10: tradução para o modo GLSL do compilador de MSL, prelúdio, link, uniforms, std140; 5 estágios (vértice, fragmento, geometria, controle e avaliação de tesselação) |
| [gl_arbprog.c](../../../userland/libsystem/gl_arbprog.c) | `ARB_vertex_program`/`ARB_fragment_program` convertidos em GLSL 1.20 |
| [gl_eval.c](../../../userland/libsystem/gl_eval.c), [gl_debug.c](../../../userland/libsystem/gl_debug.c), [gl_misc.c](../../../userland/libsystem/gl_misc.c) | Avaliadores e `glAccum`; `KHR_debug`; queries, sync, `APPLE_fence` |
| [appkit_nsopengl.c](../../../userland/libsystem/appkit_nsopengl.c) | CGL, `NSOpenGLPixelFormat`, `NSOpenGLContext`, `NSOpenGLView` |
| [glu_mos.c](../../../userland/libsystem/glu_mos.c) | GLU |

### Como o GLSL roda

O texto passa pelo pré-processador do MSL, pela tradução de `gl_glsl_tr.c` e é compilado com o prelúdio de `gl_glsl_pre.c` no modo GLSL do `mtlshader.c`. O `main` roda no interpretador do Metal. Uniforms, `in`/`out` e `gl_*` são globais na memória da biblioteca: o rasterizador escreve atributos e varyings antes de cada invocação e lê as saídas depois.

As derivadas (`dFdx`, `dFdy`, `fwidth`, e a lod implícita de `texture()` com mipmap) saem de **reexecução**: o fragmento roda antes nos vizinhos x+1 e y+1. Isso custa 3 execuções por pixel nesses shaders.

### CGL e NSOpenGL

Cada `CGLContextObj` tem um contexto GL de software. O framebuffer acompanha o tamanho da view (bounds × escala com `wantsBestResolutionOpenGLSurface`) ou o `kCGLCPSurfaceBackingSize`. `flushBuffer`/`CGLFlushDrawable` copiam o quadro para um IOSurface BGRA que vira o `contents` do layer da view, o mesmo caminho do `CAMetalLayer`. `CGLSetOffScreen` copia para a memória do app. Não há pbuffers (`grep -i pbuffer` não acha nada no arquivo).

`CGLChoosePixelFormat` devolve `kCGLBadPixelFormat` quando o processo carrega o framework do Electron, Chromium, CEF, Chrome ou Edge (`is_chromium` em `appkit_nsopengl.c`). Também recusa perfis que não sejam legado, 3.2 core ou 4.1 core.

### GLU

[glu_mos.c](../../../userland/libsystem/glu_mos.c) entrou em 2026-11-22 (`8691006d`, "corpus: lacunas de 3+ e de 2 apps fechadas, compressor bzip2 e GLU"):

- `gluPerspective`, `gluLookAt`, `gluProject`, `gluErrorString`. `gluUnProject` e `gluCheckExtension` ficam em [services_corpus.c](../../../userland/libsystem/services_corpus.c);
- quádricas (`gluSphere`, `gluCylinder`, `gluDisk`, `gluPartialDisk`) com estilo, normais, orientação e coordenadas de textura, desenhadas pela fixed function;
- tesselador (`gluNewTess` ... `gluTessEndPolygon` e a API antiga `gluBeginPolygon`): normal de Newell, ponte entre furo e contorno externo, corte de orelhas, saída em `GL_TRIANGLES` ou só contornos com `GLU_TESS_BOUNDARY_ONLY`.

Limitações vistas no código: `GLU_TESS_WINDING_RULE` é guardada e devolvida por `gluGetTessProperty`, mas o corte de orelhas não a usa. O callback de combine nunca é chamado, porque contornos que se cruzam não são tratados. Não existem `gluBuild*Mipmaps`, `gluScaleImage`, `gluOrtho2D`, `gluPickMatrix` nem NURBS.

### Cobertura e limites

- **Comandos.** 1203 comandos do GL 1.0–4.1 e das extensões que o macOS anuncia estão listados em [tools/gl_cmds.txt](../../../tools/gl_cmds.txt) (1203 linhas, conferido agora). O [opengl.md](../../opengl.md) registra os 1203 exportados (conferido com `nm`). O placar do SDK conta outra coisa: os nomes do `libGL.dylib` do SDK, onde o mOS tem 1177 de 1278 (92,1%) ([compat-cobertura.md](../../compat-cobertura.md), 2026-12-13).
- **Entraram depois do texto de limites do [opengl.md](../../opengl.md):** MSAA por amostra (PR #492), tesselação do GL 4.0 (PR #515), `gl_Layer`, `gl_ClipDistance` e transform feedback das saídas do geometry shader (`4bed6a6f`). O `gl_host` cobre todos eles (203 verificações).
- **Não existem:** subrotinas do GLSL e binários de programa (`GL_NUM_PROGRAM_BINARY_FORMATS` = 0, segundo [opengl.md](../../opengl.md)).
- **Desempenho.** O interpretador serve para UI, ferramentas e cenas simples. Não há medida de quadros por segundo com app real.
- **Nenhum app OpenGL de terceiros** foi registrado abrindo no mOS. O próprio [opengl-metal-ca-plano.md](../../opengl-metal-ca-plano.md) termina com "Próximo (OpenGL): Teste com app real na VM."

## Accelerate

Tudo é código C original do mOS (MIT, segundo o cabeçalho de cada arquivo), escrito para fechar os símbolos que apps do corpus importam. Não é a biblioteca inteira.

| Parte | Arquivos | O que tem |
|---|---|---|
| vDSP | [accelerate_wa.c](../../../userland/libsystem/accelerate_wa.c), [accelerate_mais.c](../../../userland/libsystem/accelerate_mais.c), [accelerate_corpus.c](../../../userland/libsystem/accelerate_corpus.c), [accelerate_corpus2.c](../../../userland/libsystem/accelerate_corpus2.c), [accelerate_blas.c](../../../userland/libsystem/accelerate_blas.c), `vscode_media.c` | 106 funções `vDSP_*` com corpo: vetoriais em float e double, biquad, FFT real e complexa (`fft_zrip` em `vscode_media.c`, `fft_zip`, `fft_zop`, `fft_zropD`), DFT |
| vImage | `accelerate_vimage.c`, `accelerate_corpus.c`, `accelerate_corpus2.c`, `accelerate_wa.c` | 92 funções `vImage*` com corpo: alfa, permutação, espelho, rotação, warp afim, convolução, morfologia, YpCbCr 601/709 ↔ ARGB, `vImageConvert_AnyToAny`, ponte com `CVPixelBuffer` |
| vForce | `accelerate_mais.c`, `accelerate_wa.c`, `accelerate_corpus2.c` | 19 funções `vv*` (`vvatan2`, `vvlog`, `vvsincos`, `vvsqrt`, `vvexp`, `vvlog1pf`...) |
| BLAS | `accelerate_blas.c`, `accelerate_mais.c` | Interface Fortran de nível 2/3 (`dgemm_`, `zgemm_`...) e `cblas_*` de nível 1 a 3 |
| LAPACK | [accelerate_lapack.c](../../../userland/libsystem/accelerate_lapack.c), `accelerate_corpus.c` | `getrf/getrs/getri/gesv`, `potrf`, `trtri`, `geqrf`+`orgqr`, `syevd/heevd` (Jacobi), `gesdd`, `geev`, `gelsd`, `posv`, `gels`, nas interfaces `x_` e `$NEWLAPACK`, para s/d/c/z. Tudo calcula em complexo double |
| vBigNum | `accelerate_corpus.c` | `vU256Add`, `vU256Divide`, `vU128FullMultiply` |
| BNNS | [bnns_matmul.c](../../../userland/libsystem/bnns_matmul.c) | Só `BNNSFilterCreateLayerBroadcastMatMul`, `BNNSFilterApplyTwoInput`, `BNNSFilterDestroy`, em float32. Layout coluna-maior e outros tipos de dado devolvem NULL |

As contagens de `vDSP_`, `vImage` e `vv` são definições com corpo achadas por expressão regular nos `.c` em 2026-12-13. Funções geradas por macro podem ter ficado de fora. Pelo placar do SDK, o mOS tem 106 de 469 nomes do `libvDSP.dylib`, 96 de 782 do vImage, 91 de 1432 do `libBLAS.dylib`, 100 de 10014 do `libLAPACK.dylib`, 4 de 392 do `libBNNS.dylib` e 0 de 462 do `libSparse.dylib` ([compat-cobertura.md](../../compat-cobertura.md)). Não há implementação da LinearAlgebra (`la_matrix`, `la_object`): os arquivos `la_*.c` do libSystem são do LocalAuthentication.

Não há SIMD explícito: o código é C escalar, e a vetorização fica com o compilador.

## CoreML e Vision

Nenhum dos dois usa o Metal ou o Accelerate do mOS. Os dois foram escritos para o que apps específicos importam.

- **CoreML** ([coreml.c](../../../userland/libsystem/coreml.c), 2026-11-10). Só o `MLDictionaryFeatureProvider` tem comportamento, para a voz do OpenBot: `initWithDictionary:error:`, `featureValueForName:`, `featureNames`, subscript. `MLModel`, `MLModelConfiguration`, `MLMultiArray` e `MLFeatureValue` são classes vazias em [vscode_fwclasses.c](../../../userland/libsystem/vscode_fwclasses.c). Não existe `modelWithContentsOfURL:`, `compileModelAtURL:` nem `predictionFromFeatures:`, então **não há inferência**. Placar: 10 de 1327 nomes ([compat-cobertura.md](../../compat-cobertura.md)). Teste: [tools/coremltest.c](../../../tools/coremltest.c), 15/15 (host, 2026-12-13), só do mapa de `coreml_dict.inc`.
- **Vision** ([vision.c](../../../userland/libsystem/vision.c), [vision_more.c](../../../userland/libsystem/vision_more.c), [vision_core2.c](../../../userland/libsystem/vision_core2.c)). Algoritmos clássicos, sem rede neural:
  - QR Code versões 1–40 com Reed-Solomon, EAN-13, UPC-A, EAN-8 e Code 128;
  - feature print de 96 floats, retângulos por Sobel;
  - contornos com hierarquia, saliência por contraste (mapa 68×68), alinhamento por translação, rastreamento por correlação (2026-11-16, `7e252b19`).

  Rostos, texto, humanos e classificação dependem dos modelos da Apple, que o mOS não tem. Esses pedidos executam e terminam com `results` vazio e sem erro, como o macOS faria para uma imagem sem rostos. Teste: [tools/vision_core2_test.sh](../../../tools/vision_core2_test.sh), `vision_core2: ok` (host, 2026-12-13), só dos algoritmos de `vision_core2.c`. A decodificação de QR do `vision.c` não tem teste de host.

## Testes

Todos de host, a partir da raiz do repositório, sem kernel. No macOS, `exp10` se chama `__exp10`, daí os `-D` (o `tools/build.sh` faz o mesmo).

| Teste | Comando | Resultado | Onde e quando | No `tools/build.sh`? |
|---|---|---|---|---|
| OpenGL | linha `gl_host` do `tools/build.sh` (inclui `mtltex.c`, `mtlshader.c`, `mtlexec.c`, `mslspirv.c`) | `gl_host: 203/203 ok` | Host macOS, 2026-12-13 | Sim |
| MSAA do Metal | comandos no topo de [tools/metal_msaa_host.c](../../../tools/metal_msaa_host.c), com `zig cc` e `-Dexp10=__exp10 -Dexp10f=__exp10f` | `metal_msaa: 18/18 ok` | Host macOS, 2026-12-13 | Não |
| ABI de GPU + SPIR-V | comandos no topo de [tools/host-metal-gpu.c](../../../tools/host-metal-gpu.c) | `host-metal-gpu ok` | Host macOS, 2026-12-13 | Não |
| Montador GFX9 | `gcc -std=gnu11 -O1 -I userland/libsystem tools/amdisa_host.c userland/libsystem/amdisa.c` | `amdisa: 19/19 ok` | Host macOS, 2026-12-13 | Sim |
| Driver de usuário AMD | linhas `amdws_host` do `tools/build.sh` | `amdws: 18/18 ok` | Host macOS, 2026-12-13 | Sim |
| Compilador Metal → GCN | topo de [tools/amdcc_host.c](../../../tools/amdcc_host.c) | `amdcc: 12/12 ok` | Host macOS, 2026-12-13 | Não |
| GLU | `ZIG=$(which zig) bash tools/glu_mos_test.sh <dir>` | `glu_mos: 8/8 ok` | Host macOS, 2026-12-13 | Sim |
| vImage | `cc -O1 -w tools/accelerate_vimage_test.c userland/libsystem/accelerate_vimage.c -lm` | `accelerate_vimage: 16/16 ok` | Host macOS, 2026-12-13 | Sim |
| Accelerate do corpus | `bash tools/accelerate_corpus_test.sh <dir>` e `accelerate_corpus2_test.sh` | `16/16 ok` e `24/24 ok` | Host macOS, 2026-12-13 | Sim |
| BLAS | `gcc -O1 tools/accelerate_blas_test.c userland/libsystem/accelerate_blas.c -lm` | `blas: 189/189 ok` | Host macOS, 2026-12-13 | Não |
| BNNS | `bash tools/bnns_test.sh` (ou a linha `gcc` dele) | `bnns: ok` | Host macOS, 2026-12-13 | Não |
| Vision | `bash tools/vision_core2_test.sh` | `vision_core2: ok` | Host macOS, 2026-12-13 | Não |
| CoreML | `gcc -std=c11 -O1 tools/coremltest.c` | `coremltest: 15/15 PASS` | Host macOS, 2026-12-13 | Não |
| AIR | topo de [tools/airlower_test.c](../../../tools/airlower_test.c) | "0 falhas" ([metallib-air.md](../../metallib-air.md)) | Não reexecutado. No macOS falha a compilação (`off_t` de `sys.h` contra o SDK) | Não |
| LAPACK, vDSP/vForce | [tools/accelerate_lapack_test.c](../../../tools/accelerate_lapack_test.c), [tools/accelerate_mais_test.c](../../../tools/accelerate_mais_test.c) | — | Não reexecutados. No macOS arm64 o link falha: o teste chama `dgesv$NEWLAPACK` e o símbolo Mach-O sai com outro prefixo | Não |
| Overlay Swift | [tools/mtl_vbufs_test.c](../../../tools/mtl_vbufs_test.c) | "ok" (PR #449, [opengl-metal-ca-plano.md](../../opengl-metal-ca-plano.md)) | Não reexecutado. No macOS o link pede `objc_msgSend` | Não |
| CGL/NSOpenGL | [tools/nsopengl_host.c](../../../tools/nsopengl_host.c) | "0 falhas" ([opengl.md](../../opengl.md)) | Não reexecutado | Não |
| Metal de ponta a ponta | [userland/tests-metal/main.c](../../../userland/tests-metal/main.c) via [tools/build-metaltest.ps1](../../../tools/build-metaltest.ps1) e `machotest` | 14 verificações. "14/14 no log serial" no QEMU em 7 nov. ([metal.md](../../metal.md)) | Não reexecutado. Só há script para Windows, e o `build.ps1 -Tests` não o inclui | Não |
| Parser de `.metallib` | [tools/airdump.c](../../../tools/airdump.c) | 14 `.metallib` do WhatsApp lidos sem erro ([metallib-air.md](../../metallib-air.md)) | Não reexecutado: os arquivos não estão no checkout | Não |

Para contribuir com o Metal ou o OpenGL, o ciclo mais curto é o `gl_host`: ele compila o compilador e o interpretador compartilhados e roda em segundos. Um recurso novo do rasterizador do Metal pede um teste no estilo do `metal_msaa_host`, que monta texturas e pipeline direto, sem o runtime ObjC. Os três objetos de 2026-11-16 (ICB, argument encoder, binary archive) ainda não têm teste, e um teste para eles é a contribuição mais óbvia.

## Divergências encontradas

1. **[metal.md](../../metal.md), "Limites conhecidos"**, diz que indirect command buffers, argument encoders e binary archives "devolvem nil". O código os implementa desde 2026-11-16 (`8f075f8b`): `metal_icb.c`, `metal_argenc.c` e `metal_archive.c` são registrados no fim do `cx_metal_init` por cima dos `ret_nil` de `metal.c`. O commit diz "esperando testes", e não há teste. O mesmo vale para [opengl-metal-ca-plano.md](../../opengl-metal-ca-plano.md), que os lista como "hoje nil".
2. **[metal.md](../../metal.md)** diz que "as texturas MSAA são guardadas com uma amostra". Desde 2026-11-16 (`8d15e6e2`, PR #496) há MSAA por amostra (`metal_msaa_host` 18/18).
3. **[metal.md](../../metal.md)** diz que os processos do Chromium/Electron "continuam vendo `MTLCreateSystemDefaultDevice` = nil". O helper de GPU recebe o device desde 2026-11-10 (`metal_gate.c`, `f37f7de9`). Só o processo principal, o renderer e o utility ficam sem.
4. **[opengl.md](../../opengl.md), "Limites conhecidos"**, diz que a tesselação "falha com mensagem no log", que o MSAA "guarda uma amostra" e que o geometry shader não tem `gl_Layer`, `gl_ClipDistance` nem transform feedback. Tudo isso entrou depois (PRs #492 e #515, commit `4bed6a6f`), e o `gl_host` passou de 132 para 203 verificações (203/203 no host em 2026-12-13). A tabela de progresso de [opengl-metal-ca-plano.md](../../opengl-metal-ca-plano.md) está certa.
5. **[gpu-abi.md](../../gpu-abi.md)** abre com "`MOS_GPU_ABI` vale 2", e [metal-gpu-needs.md](../../metal-gpu-needs.md) cita a ABI 2. O [kernel/include/mos_gpu.h](../../../kernel/include/mos_gpu.h) define `MOS_GPU_ABI 3u`, com `MOS_GPU_CAP_AMD`, e o próprio `gpu-abi.md` descreve a revisão 3 mais abaixo.
6. **[opengl-metal-ca-plano.md](../../opengl-metal-ca-plano.md)**, linha IOSurface, lista `IOSurfaceCreateXPCObject`/`LookupFromXPCObject` "(hoje 0)" e `IOSurfaceCreateMachPort` como faltando. `iosurface.c` implementa a porta Mach sobre entrada de memória e a variante XPC por cima dela (XPC no commit `8f075f8b`, 2026-11-16).
7. **Compilador para a AMD.** O título do commit `8f075f8b` fala em "compilador Metal->GCN". Ele existe (`amdcc.c`, 12/12 num emulador de wave no host), mas nada no libSystem o chama, e nenhum shader de app roda na GPU. Quem ler só o título pode achar que o Metal já usa a Vega.
8. **Na tarefa deste manual**, `la_*` aparece junto do Accelerate. No código, `la_fw.c` e `la_eval.c` são do LocalAuthentication. Não há LinearAlgebra (`la_matrix`) no libSystem.
9. **`threadExecutionWidth` = 32 com simdgroup de 1 thread** (`cp_width` em `metal.c` e `A_SIMD_SIZE` = 1 em `mtlexec.c`). O [metal.md](../../metal.md) diz que `simd_sum` "é consistente com `[[threads_per_simdgroup]]` = 1". Isso vale dentro do shader, mas o valor que o pipeline anuncia para a CPU é outro.
