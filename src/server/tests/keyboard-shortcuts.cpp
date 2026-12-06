#include <catch2/catch_test_macros.hpp>
#include "internal/keyboard/keyboard.hpp"

TEST_CASE("single-key shortcuts parse and validate without modifiers") {
  const auto arrowRight = Keyboard::Shortcut::fromString("arrowRight");
  REQUIRE(arrowRight.isValid());
  CHECK(arrowRight.key() == Qt::Key_Right);
  CHECK_FALSE(arrowRight.hasMods());
  CHECK(arrowRight == Keyboard::Shortcut(Qt::Key_Right));

  const auto arrowLeft = Keyboard::Shortcut::fromString("arrowLeft");
  REQUIRE(arrowLeft.isValid());
  CHECK(arrowLeft.key() == Qt::Key_Left);
  CHECK_FALSE(arrowLeft.hasMods());

  const auto plus = Keyboard::Shortcut::fromString("+");
  REQUIRE(plus.isValid());
  CHECK(plus.key() == Qt::Key_Plus);
  CHECK_FALSE(plus.hasMods());

  const auto minus = Keyboard::Shortcut::fromString("-");
  REQUIRE(minus.isValid());
  CHECK(minus.key() == Qt::Key_Minus);
  CHECK_FALSE(minus.hasMods());

  const auto backtick = Keyboard::Shortcut::fromString("`");
  REQUIRE(backtick.isValid());
  CHECK(backtick.key() == Qt::Key_QuoteLeft);
  CHECK_FALSE(backtick.hasMods());

  const auto slash = Keyboard::Shortcut::fromString("/");
  REQUIRE(slash.isValid());
  CHECK(slash.key() == Qt::Key_Slash);
  CHECK_FALSE(slash.hasMods());

  const auto apostrophe = Keyboard::Shortcut::fromString("'");
  REQUIRE(apostrophe.isValid());
  CHECK(apostrophe.key() == Qt::Key_Apostrophe);
  CHECK_FALSE(apostrophe.hasMods());

  const auto question = Keyboard::Shortcut::fromString("?");
  REQUIRE(question.isValid());
  CHECK(question.key() == Qt::Key_Question);
  CHECK_FALSE(question.hasMods());
}

TEST_CASE("KeyPress matches unmodified single-key shortcuts and shifted punctuation") {
  CHECK(Keyboard::KeyPress(Qt::Key_Right, Qt::NoModifier).matches(Keyboard::Shortcut(Qt::Key_Right)));
  CHECK(Keyboard::KeyPress(Qt::Key_Left, Qt::NoModifier).matches(Keyboard::Shortcut(Qt::Key_Left)));
  CHECK(Keyboard::KeyPress(Qt::Key_Minus, Qt::NoModifier).matches(Keyboard::Shortcut(Qt::Key_Minus)));
  CHECK(Keyboard::KeyPress(Qt::Key_QuoteLeft, Qt::NoModifier).matches(Keyboard::Shortcut(Qt::Key_QuoteLeft)));
  CHECK(Keyboard::KeyPress(Qt::Key_Slash, Qt::NoModifier).matches(Keyboard::Shortcut(Qt::Key_Slash)));
  CHECK(
      Keyboard::KeyPress(Qt::Key_Apostrophe, Qt::NoModifier).matches(Keyboard::Shortcut(Qt::Key_Apostrophe)));

  // Numpad '+' reports KeypadModifier with no Shift
  CHECK(Keyboard::KeyPress(Qt::Key_Plus, Qt::KeypadModifier).matches(Keyboard::Shortcut(Qt::Key_Plus)));

  // Main keyboard '+' (Shift + '=') reports ShiftModifier alongside Key_Plus
  const Keyboard::KeyPress mainPlus(Qt::Key_Plus, Qt::ShiftModifier);
  CHECK(mainPlus.matches(Keyboard::Shortcut(Qt::Key_Plus)));
  CHECK(mainPlus.matches(Keyboard::Shortcut(Qt::Key_Plus, Qt::ShiftModifier)));

  // Ctrl + '+' works regardless of whether Shift was also held
  const Keyboard::KeyPress ctrlPlus(Qt::Key_Plus, Qt::ControlModifier | Qt::ShiftModifier);
  CHECK(ctrlPlus.matches(Keyboard::Shortcut(Qt::Key_Plus, Qt::ControlModifier)));

  // Shifted Question mark ('?') matches single-key '?'
  CHECK(
      Keyboard::KeyPress(Qt::Key_Question, Qt::ShiftModifier).matches(Keyboard::Shortcut(Qt::Key_Question)));

  // Letters must NOT strip Shift (Shift+A / Ctrl+Shift+A stays distinct from A / Ctrl+A)
  const Keyboard::KeyPress ctrlShiftA(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier);
  CHECK_FALSE(ctrlShiftA.matches(Keyboard::Shortcut(Qt::Key_A, Qt::ControlModifier)));
  CHECK(ctrlShiftA.matches(Keyboard::Shortcut(Qt::Key_A, Qt::ControlModifier | Qt::ShiftModifier)));

  const Keyboard::KeyPress shiftA(Qt::Key_A, Qt::ShiftModifier);
  CHECK_FALSE(shiftA.matches(Keyboard::Shortcut(Qt::Key_A)));

  // Shift+Tab arrives as Qt::Key_Backtab on Qt platforms
  CHECK(Keyboard::KeyPress(Qt::Key_Backtab, Qt::ShiftModifier)
            .matches(Keyboard::Shortcut(Qt::Key_Tab, Qt::ShiftModifier)));
  CHECK(Keyboard::KeyPress(Qt::Key_Backtab, Qt::NoModifier)
            .matches(Keyboard::Shortcut(Qt::Key_Tab, Qt::ShiftModifier)));
}
