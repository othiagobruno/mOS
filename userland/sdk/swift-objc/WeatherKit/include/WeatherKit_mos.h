/*
 * mOS — a parte ObjC que o overlay Swift do WeatherKit (../*.swift) usa: a classe CLLocation, com o mesmo nome do SDK
 * da Apple, para os nomes mangled saírem iguais ($s10WeatherKit0A7ServiceC7weather3forAA0A0VSo10CLLocationC_tYaKF).
 * No SDK ela vem do CoreLocation (módulo _LocationEssentials); um ObjC class é sempre mangled como So10CLLocationC.
 * A classe é a do libSystem (userland/libsystem/vscode_fwclasses.c), que só herda do NSObject: o overlay só cria e
 * repassa instâncias, sem chamar métodos dela. Só o overlay Swift lê este cabeçalho.
 */
#pragma once
#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

@interface CLLocation : NSObject <NSCopying, NSSecureCoding>
@end

NS_ASSUME_NONNULL_END
