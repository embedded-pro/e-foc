#include "core/platform_abstraction/NtcThermistor.hpp"
#include <cmath>
#include <gtest/gtest.h>

namespace
{
    const application::NtcDivider divider{ 10000.0f, 10000.0f, 3435.0f, foc::Celsius{ -40.0f }, foc::Celsius{ 125.0f } };

    float ReadingAt(float celsius)
    {
        const auto resistance = 10000.0f * std::exp(3435.0f * (1.0f / (celsius + 273.15f) - 1.0f / 298.15f));
        return resistance / (resistance + 10000.0f);
    }
}

TEST(NtcThermistorTest, half_the_reference_is_25_degrees)
{
    const auto temperature = application::NtcTemperature(0.5f, divider);

    ASSERT_TRUE(temperature.has_value());
    EXPECT_NEAR(25.0f, temperature->Value(), 0.01f);
}

TEST(NtcThermistorTest, a_reading_follows_the_curve_of_the_thermistor)
{
    for (const auto celsius : { -20.0f, 0.0f, 71.0f, 77.0f, 120.0f })
    {
        const auto temperature = application::NtcTemperature(ReadingAt(celsius), divider);

        ASSERT_TRUE(temperature.has_value());
        EXPECT_NEAR(celsius, temperature->Value(), 0.05f);
    }
}

TEST(NtcThermistorTest, an_open_thermistor_has_no_temperature)
{
    EXPECT_FALSE(application::NtcTemperature(1.0f, divider).has_value());
    EXPECT_FALSE(application::NtcTemperature(4090.0f / 4096.0f, divider).has_value());
}

TEST(NtcThermistorTest, a_shorted_thermistor_has_no_temperature)
{
    EXPECT_FALSE(application::NtcTemperature(0.0f, divider).has_value());
    EXPECT_FALSE(application::NtcTemperature(5.0f / 4096.0f, divider).has_value());
}
