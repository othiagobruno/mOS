//===----------------- OSLogPrivacy.swift ---------------------------------===//
//
// This source file is part of the Swift.org open source project
//
// Copyright (c) 2014 - 2020 Apple Inc. and the Swift project authors
// Licensed under Apache License v2.0 with Runtime Library Exception
//
// See https://swift.org/LICENSE.txt for license information
// See https://swift.org/CONTRIBUTORS.txt for the list of Swift project authors
//
//===----------------------------------------------------------------------===//

// This file defines the APIs for specifying privacy in the log messages and also
// the logic for encoding them in the byte buffer passed to the libtrace library.

/// Privacy options for specifying privacy level of the interpolated expressions
/// in the string interpolations passed to the log APIs.
@frozen
public struct OSLogPrivacy {

  @usableFromInline
  internal enum PrivacyOption {
    case `private`
    case `public`
    // mOS: os casos que o SDK do macOS 12+ tem, na mesma ordem (o layout é @frozen)
    case sensitive
    case auto
  }

  public enum Mask {
    /// Applies a salted hashing transformation to an interpolated value to redact it in the logs.
    ///
    /// Its purpose is to permit the correlation of identical values across multiple log lines
    /// without revealing the value itself.
    case hash
    case none
    // mOS: as máscaras de e-mail do SDK do macOS 12+, na ordem do SDK
    case _mailName
    case _mailAddress
    case _mailSubject
    case _mailSummary
    case _mailAccount
    case _mailbox
    case _mailboxPath
    case _mailAttachmentFileName
  }

  // mOS: o _MailMask do SDK (SPI do macOS 12+), que o mail(_:) traduz para a Mask
  public enum _MailMask {
    case name
    case address
    case subject
    case summary
    case account
    case mailbox
    case mailboxPath
    case attachmentFileName
  }

  @usableFromInline
  internal var privacy: PrivacyOption

  @usableFromInline
  internal var mask: Mask

  @_transparent
  @usableFromInline
  internal init(privacy: PrivacyOption, mask: Mask) {
    self.privacy = privacy
    self.mask = mask
  }

  /// Sets the privacy level of an interpolated value to public.
  ///
  /// When the privacy level is public, the value will be displayed
  /// normally without any redaction in the logs.
  @_semantics("constant_evaluable")
  @_optimize(none)
  @inlinable
  public static var `public`: OSLogPrivacy {
    OSLogPrivacy(privacy: .public, mask: .none)
  }

  /// Sets the privacy level of an interpolated value to private.
  ///
  /// When the privacy level is private, the value will be redacted in the logs,
  /// subject to the privacy configuration of the logging system.
  @_semantics("constant_evaluable")
  @_optimize(none)
  @inlinable
  public static var `private`: OSLogPrivacy {
    OSLogPrivacy(privacy: .private, mask: .none)
  }

  /// Sets the privacy level of an interpolated value to private and
  /// applies a `mask` to the interpolated value to redacted it.
  ///
  /// When the privacy level is private, the value will be redacted in the logs,
  /// subject to the privacy configuration of the logging system.
  ///
  /// If the value need not be redacted in the logs, its full value is captured as normal.
  /// Otherwise (i.e. if the value would be redacted) the `mask` is applied to
  /// the argument value and the result of the transformation is recorded instead.
  ///
  /// - Parameters:
  ///   - mask: Mask to use with the privacy option.
  @_semantics("constant_evaluable")
  @_optimize(none)
  @inlinable
  public static func `private`(mask: Mask) -> OSLogPrivacy {
    OSLogPrivacy(privacy: .private, mask: mask)
  }

  /// Auto-infers a privacy level for an interpolated value.
  ///
  /// The system will automatically decide whether the value should
  /// be captured fully in the logs or should be redacted.
  // mOS: sensitive (macOS 12+): como private, e o log unificado o trata como dado sensível
  @_semantics("constant_evaluable")
  @_optimize(none)
  @inlinable
  public static var sensitive: OSLogPrivacy {
    OSLogPrivacy(privacy: .sensitive, mask: .none)
  }

  @_semantics("constant_evaluable")
  @_optimize(none)
  @inlinable
  public static func sensitive(mask: Mask) -> OSLogPrivacy {
    OSLogPrivacy(privacy: .sensitive, mask: mask)
  }

  // mOS: mail(_:) leva o _MailMask à Mask de mesmo nome, com privacidade private
  public static func mail(_ m: _MailMask) -> OSLogPrivacy {
    let mask: Mask
    switch m {
    case .name: mask = ._mailName
    case .address: mask = ._mailAddress
    case .subject: mask = ._mailSubject
    case .summary: mask = ._mailSummary
    case .account: mask = ._mailAccount
    case .mailbox: mask = ._mailbox
    case .mailboxPath: mask = ._mailboxPath
    case .attachmentFileName: mask = ._mailAttachmentFileName
    }
    return OSLogPrivacy(privacy: .private, mask: mask)
  }

  @_semantics("constant_evaluable")
  @_optimize(none)
  @inlinable
  public static var auto: OSLogPrivacy {
    OSLogPrivacy(privacy: .auto, mask: .none)
  }

  /// Auto-infers a privacy level for an interpolated value and applies a `mask`
  /// to the interpolated value to redacted it when necessary.
  ///
  /// The system will automatically decide whether the value should
  /// be captured fully in the logs or should be redacted.
  /// If the value need not be redacted in the logs, its full value is captured as normal.
  /// Otherwise (i.e. if the value would be redacted) the `mask` is applied to
  /// the argument value and the result of the transformation is recorded instead.
  ///
  /// - Parameters:
  ///   - mask: Mask to use with the privacy option.
  @_semantics("constant_evaluable")
  @_optimize(none)
  @inlinable
  public static func auto(mask: Mask) -> OSLogPrivacy {
    OSLogPrivacy(privacy: .auto, mask: mask)
  }

  /// Return an argument flag for the privacy option., as defined by the
  /// os_log ABI, which occupies four least significant bits of the first byte of the
  /// argument header. The first two bits are used to indicate privacy and
  /// the other two are reserved.
  @inlinable
  @_semantics("constant_evaluable")
  @_optimize(none)
  internal var argumentFlag: UInt8 {
    switch privacy {
    case .private:
      return 0x1
    case .public:
      return 0x2
    case .sensitive:
      return 0x5   // mOS: private | sensível, o valor do SDK
    default:
      return 0
    }
  }

  @inlinable
  @_semantics("constant_evaluable")
  @_optimize(none)
  internal var isAtleastPrivate: Bool {
    switch privacy {
    case .public:
      return false
    case .auto:
      return false
    default:
      return true
    }
  }

  @inlinable
  @_semantics("constant_evaluable")
  @_optimize(none)
  internal var needsPrivacySpecifier: Bool {
    if case .hash = mask {
      return true
    }
    switch privacy {
    case .auto:
      return false
    default:
      return true
    }
  }

  @inlinable
  @_transparent
  internal var hasMask: Bool {
    // mOS: qualquer máscara além de none (hash e as de e-mail)
    if case .none = mask {
      return false
    }
    return true
  }


  /// A 64-bit value obtained by interpreting the mask name as a little-endian unsigned
  /// integer.
  @inlinable
  @_transparent
  internal var maskValue: UInt64 {
    // mOS: o nome da máscara (o texto do maskSpecifier, até 8 bytes) lido como inteiro little-endian:
    // "hash" = 'h' | 'a' << 8 | 's' << 16 | 'h' << 24
    switch mask {
    case ._mailName: return 0x656d616e6c69616d                // "mailname"
    case ._mailAddress: return 0x726464616c69616d             // "mailaddr"
    case ._mailSubject: return 0x6a6275736c69616d             // "mailsubj"
    case ._mailSummary: return 0x6d6d75736c69616d             // "mailsumm"
    case ._mailAccount: return 0x6f6363616c69616d             // "mailacco"
    case ._mailbox: return 0x786f626c69616d                   // "mailbox"
    case ._mailboxPath: return 0x7075626d6c69616d             // "mailmbup"
    case ._mailAttachmentFileName: return 0x617474616c69616d  // "mailatta"
    case .hash, .none: return 0x68736168                      // "hash"
    @unknown default: return 0x68736168
    }
  }

  // mOS: o texto da máscara no especificador (%{private,mask.mailname}s)
  @inlinable
  @_transparent
  internal var maskSpecifier: String {
    switch mask {
    case ._mailName: return "mailname"
    case ._mailAddress: return "mailaddr"
    case ._mailSubject: return "mailsubj"
    case ._mailSummary: return "mailsumm"
    case ._mailAccount: return "mailacco"
    case ._mailbox: return "mailbox"
    case ._mailboxPath: return "mailmbup"
    case ._mailAttachmentFileName: return "mailatta"
    case .hash, .none: return "hash"
    @unknown default: return "hash"
    }
  }


  /// Return an os log format specifier for this `privacy` level. The
  /// format specifier goes within curly braces e.g. %{private} in the format
  /// string passed to the os log ABI.
  @inlinable
  @_semantics("constant_evaluable")
  @_optimize(none)
  internal var privacySpecifier: String? {
    let hasMask = self.hasMask
    var isAuto = false
    if case .auto = privacy {
      isAuto = true
    }
    if isAuto, !hasMask {
      return nil
    }
    var specifier: String
    switch privacy {
    case .public:
      specifier = "public"
    case .private:
      specifier = "private"
    case .sensitive:
      specifier = "sensitive"   // mOS
    default:
      specifier = ""
    }
    if hasMask {
      if !isAuto {
        specifier += ","
      }
      specifier += "mask."
      specifier += maskSpecifier   // mOS: hash ou a máscara de e-mail
    }
    return specifier
  }
}

