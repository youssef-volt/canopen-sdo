#include <gtest/gtest.h>

#include "canopen/bus.hpp"
#include "canopen/client.hpp"
#include "canopen/slave.hpp"

using namespace canopen;

namespace {

struct Fixture {
  Fixture() : slave(bus, node), client(bus, node) {
    slave.add(0x1000, 0, 0x00020192, 4, false);  // device type, four bytes
    slave.add(0x1001, 0, 0x00, 1, false);        // error register, one byte
    slave.add(0x1017, 0, 1000, 2, true);         // heartbeat time, two bytes
    slave.add(0x6040, 0, 0x0000, 2, true);       // controlword
    slave.add(0x6041, 0, 0x0250, 2, false);      // statusword
    slave.add(0x2100, 0, 0x00000000, 4, true);   // vendor object, four bytes
    slave.add(0x2101, 0, 0x00, 1, true);         // vendor object, one byte
  }

  Bus bus;
  std::uint8_t node = 5;
  Slave slave;
  Client client;
};

}  // namespace

TEST(Identifiers, CobIdPutsTheNodeInTheLowSevenBits) {
  EXPECT_EQ(cob_id(Function::SdoReceive, 5), 0x605u);
  EXPECT_EQ(cob_id(Function::SdoTransmit, 5), 0x585u);
  EXPECT_EQ(cob_id(Function::Heartbeat, 0x7F), 0x77Fu);
  Frame f;
  f.id = 0x605;
  EXPECT_EQ(node_of(f), 5);
}

TEST(Upload, FourByteObject) {
  Fixture f;
  EXPECT_EQ(f.client.upload(0x1000, 0), 0x00020192u);
  EXPECT_EQ(f.slave.uploads(), 1u);
}

TEST(Upload, OneByteObjectComesBackInTheLowByte) {
  Fixture f;
  f.slave.add(0x1001, 0, 0x42, 1, false);
  EXPECT_EQ(f.client.upload(0x1001, 0), 0x42u);
}

TEST(Upload, TwoByteObjectIsLittleEndian) {
  Fixture f;
  f.slave.add(0x6041, 0, 0x1234, 2, false);
  EXPECT_EQ(f.client.upload(0x6041, 0), 0x1234u);
}

TEST(Upload, MissingObjectAbortsWithObjectDoesNotExist) {
  Fixture f;
  try {
    f.client.upload(0x2222, 0);
    FAIL() << "expected an abort";
  } catch (const SdoError& e) {
    EXPECT_EQ(e.code, AbortCode::ObjectDoesNotExist);
    EXPECT_NE(std::string(e.what()).find("object does not exist"), std::string::npos) << e.what();
  }
  EXPECT_EQ(f.slave.aborts(), 1u);
}

TEST(Download, TwoByteValueLandsInTheDictionary) {
  Fixture f;
  f.client.download(0x6040, 0, 0x0006, 2);
  EXPECT_EQ(f.slave.value(0x6040, 0), 0x0006u);
  EXPECT_EQ(f.client.upload(0x6040, 0), 0x0006u);
}

TEST(Download, FourByteValueLandsInTheDictionary) {
  Fixture f;
  f.client.download(0x2100, 0, 0xDEADBEEF, 4);
  EXPECT_EQ(f.slave.value(0x2100, 0), 0xDEADBEEFu);
  EXPECT_EQ(f.client.upload(0x2100, 0), 0xDEADBEEFu);
}

TEST(Download, WritingAReadOnlyObjectAborts) {
  Fixture f;
  try {
    f.client.download(0x6041, 0, 1, 2);
    FAIL() << "expected an abort";
  } catch (const SdoError& e) {
    EXPECT_EQ(e.code, AbortCode::ReadOnlyObject);
  }
  EXPECT_EQ(f.slave.value(0x6041, 0), 0x0250u);
}

TEST(Download, AWiderValueThanTheObjectHoldsIsRefused) {
  Fixture f;
  try {
    f.client.download(0x2101, 0, 0x1234, 2);  // that object holds one byte
    FAIL() << "expected an abort";
  } catch (const SdoError& e) {
    EXPECT_EQ(e.code, AbortCode::ValueRangeExceeded);
  }
}

TEST(Download, AnImpossibleSizeIsRefusedBeforeItHitsTheBus) {
  Fixture f;
  try {
    f.client.download(0x6040, 0, 1, 3);
    FAIL() << "expected an abort";
  } catch (const SdoError& e) {
    EXPECT_EQ(e.code, AbortCode::CommandSpecifierInvalid);
  }
  EXPECT_EQ(f.bus.sent(), 0u);
}

TEST(Nmt, StartPutsTheNodeInOperational) {
  Fixture f;
  EXPECT_EQ(f.slave.state(), NmtState::PreOperational);
  f.client.nmt(NmtCommand::Start);
  EXPECT_EQ(f.slave.state(), NmtState::Operational);
  f.client.nmt(NmtCommand::Stop);
  EXPECT_EQ(f.slave.state(), NmtState::Stopped);
  f.client.nmt(NmtCommand::EnterPreOperational);
  EXPECT_EQ(f.slave.state(), NmtState::PreOperational);
}

TEST(Nmt, ACommandForAnotherNodeIsIgnored) {
  Fixture f;
  Frame frame;
  frame.id = 0;
  frame.len = 2;
  frame.data[0] = static_cast<std::uint8_t>(NmtCommand::Start);
  frame.data[1] = 9;  // not this node
  f.bus.send(frame);
  f.bus.pump();
  EXPECT_EQ(f.slave.state(), NmtState::PreOperational);
  EXPECT_EQ(f.slave.nmt_commands(), 0u);
}

TEST(Heartbeat, CarriesTheStateByte) {
  Fixture f;
  f.client.nmt(NmtCommand::Start);
  f.slave.heartbeat();
  EXPECT_EQ(f.client.heartbeat_state(), NmtState::Operational);
}

TEST(Heartbeat, WithNoHeartbeatTheStateIsUnknown) {
  Fixture f;
  EXPECT_EQ(f.client.heartbeat_state(), NmtState::Unknown);
}

TEST(Bus, FramesForAbsentNodesAreCountedAndDropped) {
  Bus bus;
  Frame frame;
  frame.id = cob_id(Function::SdoReceive, 99);
  frame.len = 8;
  bus.send(frame);
  EXPECT_EQ(bus.pump(), 0u);
  EXPECT_EQ(bus.undelivered(), 1u);
}

TEST(Client, ANodeThatNeverAnswersIsATimeoutNotAHang) {
  Bus bus;
  Client client(bus, 5, 2);  // nobody is on this bus
  try {
    client.upload(0x1000, 0);
    FAIL() << "expected a timeout";
  } catch (const SdoError& e) {
    EXPECT_TRUE(e.timeout);
  }
}

TEST(Slave, AnUnknownCommandIsRefused) {
  Fixture f;
  Frame frame;
  frame.id = cob_id(Function::SdoReceive, f.node);
  frame.len = 8;
  frame.data[0] = 0x21;  // not an SDO command
  frame.data[1] = 0x00;
  frame.data[2] = 0x60;
  frame.data[3] = 0x00;
  f.bus.send(frame);
  f.bus.pump();
  EXPECT_EQ(f.slave.aborts(), 1u);
}
