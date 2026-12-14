/*
 * mOS — a parte C que o overlay Swift do TelephonyMessagingKit (../*.swift) usa: o CLLocationCoordinate2D do
 * CoreLocation, com o mesmo nome e o mesmo layout do SDK (dois double), para o nome mangled do caso
 * RCSService.Business.ShowLocationAction.Method.coordinates sair igual (So22CLLocationCoordinate2DV). No SDK ele vem
 * do módulo _LocationEssentials; um struct C é sempre mangled como So<nome>V. Só o overlay Swift lê este cabeçalho.
 */
#pragma once

typedef double CLLocationDegrees;

typedef struct CLLocationCoordinate2D {
    CLLocationDegrees latitude;
    CLLocationDegrees longitude;
} CLLocationCoordinate2D;
