#include <cstdio>

#include "check.h"

void testArrivalNotice();
void testAspectFit();
void testAudioMixer();
void testAutoLevel();
void testChannelProfile();
void testColourAdjust();
void testDelayLine();
void testDisplayRate();
void testEffectChain();
void testLineQuality();
void testLook();
void testMenuRules();
void testMicFeed();
void testNameMatch();
void testSlotOrder();
void testNv12();
void testPlaneRotate();
void testPreshowCheck();
void testProjectTemplate();
void testQualityPolicy();
void testRecovery();
void testResampler();
void testRateBridge();
void testRole();
void testRouteMatrix();
void testSdkToken();
void testShowLog();
void testShowReport();
void testOsc();
void testOutputLimiter();
void testPngWriter();
void testSlotOutput();
void testFrameDelay();
void testCursorPlace();
void testImageRules();
void testSlotRecorder();
void testTestTone();
void testUpdatePolicy();
void testWatcher();
void testWavWriter();
void testYuv();

int main() {
  testArrivalNotice();
  testAspectFit();
  testAudioMixer();
  testAutoLevel();
  testChannelProfile();
  testColourAdjust();
  testDelayLine();
  testDisplayRate();
  testEffectChain();
  testLineQuality();
  testLook();
  testMenuRules();
  testMicFeed();
  testNameMatch();
  testSlotOrder();
  testNv12();
  testPlaneRotate();
  testPreshowCheck();
  testProjectTemplate();
  testQualityPolicy();
  testRecovery();
  testResampler();
  testRateBridge();
  testRole();
  testRouteMatrix();
  testSdkToken();
  testShowLog();
  testShowReport();
  testOsc();
  testOutputLimiter();
  testPngWriter();
  testSlotOutput();
  testFrameDelay();
  testCursorPlace();
  testImageRules();
  testSlotRecorder();
  testTestTone();
  testUpdatePolicy();
  testWatcher();
  testWavWriter();
  testYuv();
  if (testing::failures() == 0) {
    std::printf("all tests passed\n");
    return 0;
  }
  std::printf("%d check(s) failed\n", testing::failures());
  return 1;
}
