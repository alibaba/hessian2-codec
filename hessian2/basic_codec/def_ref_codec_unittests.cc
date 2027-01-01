#include <iostream>
#include <limits>
#include <type_traits>

#include "gtest/gtest.h"
#include "hessian2/basic_codec/def_ref_codec.hpp"
#include "hessian2/object.hpp"

namespace Hessian2 {

class DefinitionTest : public testing::Test {
 public:
  std::string classDefinition(int32_t field_count,
                              const std::vector<std::string>& field_names) {
    std::string data{'C'};
    Hessian2::Encoder encoder(data);
    encoder.encode<std::string>("example.Type");
    encoder.encode<int32_t>(field_count);
    for (const auto& field_name : field_names) {
      encoder.encode<std::string>(field_name);
    }
    return data;
  }

  void decodeSucc(absl::string_view data, Object::Definition out) {
    Hessian2::Decoder decoder(data);
    auto output = decoder.decode<Object::Definition>();
    EXPECT_EQ(out, *output);
    EXPECT_EQ(1, decoder.offset());
  }

  void decodeFail(absl::string_view data) {
    Hessian2::Decoder decoder(data);
    auto output = decoder.decode<Object::Definition>();
    EXPECT_EQ(nullptr, output);
  }
};

// Insufficient Data
TEST_F(DefinitionTest, InsufficientData) {
  {
    std::string data;
    decodeFail(data);
  }

  {
    std::string data{'C'};
    decodeFail(data);
  }

  {
    std::string data{'C', 0x05, 'h', 'e'};
    decodeFail(data);
  }
}

TEST_F(DefinitionTest, NegativeFieldCount) {
  for (const int32_t field_count : {-1, std::numeric_limits<int32_t>::min()}) {
    SCOPED_TRACE(field_count);
    const std::string data = classDefinition(field_count, {});
    Hessian2::Decoder decoder(data);
    std::unique_ptr<Object::Definition> output;
    EXPECT_NO_THROW(output = decoder.decode<Object::Definition>());
    EXPECT_EQ(nullptr, output);
    EXPECT_EQ(0, decoder.getDefRefSize());
  }
}

TEST_F(DefinitionTest, ZeroFieldDefinition) {
  const std::string data = classDefinition(0, {});
  Hessian2::Decoder decoder(data);
  auto output = decoder.decode<Object::Definition>();
  ASSERT_NE(nullptr, output);
  EXPECT_EQ("example.Type", output->data_->type_);
  EXPECT_TRUE(output->data_->field_names_.empty());
  EXPECT_EQ(1, decoder.getDefRefSize());
  EXPECT_EQ(data.size(), decoder.offset());
}

TEST_F(DefinitionTest, SmallFieldDefinition) {
  const std::vector<std::string> field_names{"first", "second"};
  const std::string data = classDefinition(2, field_names);
  Hessian2::Decoder decoder(data);
  auto output = decoder.decode<Object::Definition>();
  ASSERT_NE(nullptr, output);
  EXPECT_EQ("example.Type", output->data_->type_);
  EXPECT_EQ(field_names, output->data_->field_names_);
  EXPECT_EQ(1, decoder.getDefRefSize());
  EXPECT_EQ(data.size(), decoder.offset());
}

TEST_F(DefinitionTest, TruncatedPositiveFieldCount) {
  const std::string data = classDefinition(32, {});
  Hessian2::Decoder decoder(data);
  std::unique_ptr<Object::Definition> output;
  EXPECT_NO_THROW(output = decoder.decode<Object::Definition>());
  EXPECT_EQ(nullptr, output);
  EXPECT_EQ(0, decoder.getDefRefSize());
}

TEST_F(DefinitionTest, TruncatedFieldNamesDoNotRegisterDefinition) {
  const std::string data =
      classDefinition(1, {"existing"}) + classDefinition(2, {"incomplete"});
  Hessian2::Decoder decoder(data);
  auto first = decoder.decode<Object::Definition>();
  ASSERT_NE(nullptr, first);
  ASSERT_EQ(1, decoder.getDefRefSize());
  std::unique_ptr<Object::Definition> output;
  EXPECT_NO_THROW(output = decoder.decode<Object::Definition>());
  EXPECT_EQ(nullptr, output);
  ASSERT_EQ(1, decoder.getDefRefSize());
  EXPECT_EQ(first->data_, decoder.getDefRefVec().front());
  EXPECT_EQ(std::vector<std::string>{"existing"}, first->data_->field_names_);
}

TEST(DefRefCodecTest, Decode) {
  {
    unsigned char buf[] = {'C',  0x05, 'h', 'e', 'l', 'l',  'o',  0x92,
                           0x05, 'c',  'o', 'l', 'o', 'r',  0x05, 'm',
                           'o',  'd',  'e', 'l', 'O', 0x90, 0x60, 0x61};
    std::string data(reinterpret_cast<char *>(buf), sizeof(buf));
    Hessian2::Decoder decoder(data);
    Object::RawDefinition def;
    def.type_ = "hello";
    def.field_names_.push_back("color");
    def.field_names_.push_back("model");

    auto output = decoder.decode<Object::Definition>();
    EXPECT_EQ(def, *output->data_);
    EXPECT_EQ(1, decoder.getDefRefSize());

    auto output2 = decoder.decode<Object::Definition>();
    EXPECT_EQ(def, *output2->data_);
    EXPECT_EQ(output->data_, output2->data_);
    EXPECT_EQ(1, decoder.getDefRefSize());

    auto output3 = decoder.decode<Object::Definition>();
    EXPECT_EQ(def, *output3->data_);
    EXPECT_EQ(output3->data_, output2->data_);
    EXPECT_EQ(output3->data_, output->data_);
    EXPECT_EQ(1, decoder.getDefRefSize());

    auto output4 = decoder.decode<Object::Definition>();
    EXPECT_TRUE(output4 == nullptr);
  }
}

TEST(DefRefCodecTest, encode) {
  {
    unsigned char buf[] = {'C',  0x05, 'h', 'e', 'l', 'l', 'o',
                           0x92, 0x05, 'c', 'o', 'l', 'o', 'r',
                           0x05, 'm',  'o', 'd', 'e', 'l', 0x60};
    std::string data(reinterpret_cast<char *>(buf), sizeof(buf));
    Object::RawDefinition def;
    def.type_ = "hello";
    def.field_names_.push_back("color");
    def.field_names_.push_back("model");
    std::string output;
    Hessian2::Encoder encoder(output);

    encoder.encode(def);
    EXPECT_EQ(1, encoder.getDefRefSize());
    EXPECT_EQ(data, output);
  }
}

}  // namespace Hessian2
