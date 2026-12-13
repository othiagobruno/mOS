/*
 * mOS libSystem — SceneKit: as constantes de string que os apps leem ou passam ao SCNLight e ao SCNParticleSystem.
 * As classes (SCNNode, SCNScene, SCNView, SCNLight...) são as classes vazias do classes_corpus.c: não há
 * renderizador de cena no mOS, então estas chaves só servem para comparar e guardar (light.type = SCNLightTypeOmni,
 * handlers de propriedade de partícula). Os valores são os do SceneKit.
 */
#include "foundation.h"

extern cx_class_t NSConstantString_c __asm__("__CFConstantStringClassReference");
#define SCN_KS(sym, val) static nsstr_t sym##_o = {&NSConstantString_c, 0, (char *)val, sizeof(val) - 1}; id sym = (id)&sym##_o;

/* SCNLight.type */
SCN_KS(SCNLightTypeAmbient, "ambient") SCN_KS(SCNLightTypeOmni, "omni") SCN_KS(SCNLightTypeDirectional, "directional")
SCN_KS(SCNLightTypeSpot, "spot") SCN_KS(SCNLightTypeIES, "ies") SCN_KS(SCNLightTypeProbe, "probe") SCN_KS(SCNLightTypeArea, "area")
/* SCNParticleProperty */
SCN_KS(SCNParticlePropertyPosition, "position") SCN_KS(SCNParticlePropertyAngle, "angle")
SCN_KS(SCNParticlePropertyRotationAxis, "rotationAxis") SCN_KS(SCNParticlePropertyVelocity, "velocity")
SCN_KS(SCNParticlePropertyAngularVelocity, "angularVelocity") SCN_KS(SCNParticlePropertyLife, "life")
SCN_KS(SCNParticlePropertyColor, "color") SCN_KS(SCNParticlePropertyOpacity, "opacity") SCN_KS(SCNParticlePropertySize, "size")
SCN_KS(SCNParticlePropertyFrame, "frame") SCN_KS(SCNParticlePropertyFrameRate, "frameRate")
SCN_KS(SCNParticlePropertyBounce, "bounce") SCN_KS(SCNParticlePropertyCharge, "charge") SCN_KS(SCNParticlePropertyFriction, "friction")
SCN_KS(SCNParticlePropertyContactPoint, "contactPoint") SCN_KS(SCNParticlePropertyContactNormal, "contactNormal")
