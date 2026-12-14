/*
 * mOS libSystem — MetricKit: o número e a linha what(1) da versão que o MetricKit.framework exporta, com os valores do
 * framework do macOS (MetricKitVersionNumber = 1, "@(#)PROGRAM:MetricKit  PROJECT:MetricKit-1\n"). As classes MX* ficam
 * em fw_small.c; o overlay Swift (MetricManager e os relatórios) em userland/sdk/swift-objc/MetricKit.
 */

const double MetricKitVersionNumber = 1;
const unsigned char MetricKitVersionString[] = "@(#)PROGRAM:MetricKit  PROJECT:MetricKit-1\n";
