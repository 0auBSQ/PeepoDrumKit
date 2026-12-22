#pragma once

#include "core_beat.h"
#include "core_io.h"
#include "core_string.h"
#include <array>
#include <charconv>
#include <cmath>

namespace PeepoDrumKit::Interpolation
{
	// Parse once into a postfix program. Neither parsing nor evaluation recurses
	// on user input. Only the listed operators and functions can be called.
	struct Formula
	{
		static constexpr double Pi = 3.14159265358979323846;
		enum class Op { Number, Variable, Add, Sub, Mul, Div, Neg, Pow, Group, Sin, Cos, Sqrt, Abs, Min, Max, Clamp, Step };
		struct Instruction { Op Code; double Number = 0; };
		std::vector<Instruction> Program;
		std::array<double, 513> Samples = {};

		bool Evaluate(double t, double& result, std::vector<double>& stack) const
		{
			stack.clear();
			auto pop = [&] { double v = stack.back(); stack.pop_back(); return v; };
			for (auto instruction : Program)
			{
				switch (instruction.Code)
				{
				case Op::Number: stack.push_back(instruction.Number); break;
				case Op::Variable: stack.push_back(t); break;
				case Op::Add: { auto b = pop(); stack.back() += b; } break;
				case Op::Sub: { auto b = pop(); stack.back() -= b; } break;
				case Op::Mul: { auto b = pop(); stack.back() *= b; } break;
				case Op::Div: { auto b = pop(); if (b == 0) return false; stack.back() /= b; } break;
				case Op::Neg: stack.back() = -stack.back(); break;
				case Op::Pow: { auto b = pop(); stack.back() = std::pow(stack.back(), b); } break;
				// Exact zeros at quarter turns avoid stray imaginary components on export.
				case Op::Sin: stack.back() = std::fmod(stack.back(), Pi) == 0 ? 0 : std::sin(stack.back()); break;
				case Op::Cos: stack.back() = std::abs(std::remainder(stack.back(), Pi)) == Pi / 2 ? 0 : std::cos(stack.back()); break;
				case Op::Sqrt: stack.back() = std::sqrt(stack.back()); break;
				case Op::Abs: stack.back() = std::abs(stack.back()); break;
				case Op::Min: { auto b = pop(); stack.back() = std::min(stack.back(), b); } break;
				case Op::Max: { auto b = pop(); stack.back() = std::max(stack.back(), b); } break;
				case Op::Clamp:
				{
					const auto hi = pop(), lo = pop();
					if (hi < lo) return false;
					stack.back() = std::clamp(stack.back(), lo, hi);
				} break;
				case Op::Step: { auto x = pop(); stack.back() = x < stack.back() ? 0 : 1; } break;
				default: return false;
				}
				if (!std::isfinite(stack.back())) return false;
			}
			if (stack.size() != 1) return false;
			result = stack.back();
			return true;
		}

		std::string Compile(std::string_view text)
		{
			Program.clear();
			struct Operator { Op Code; int Priority; int Commas = 0; };
			std::vector<Operator> ops;
			auto emit = [&] { Program.push_back({ ops.back().Code }); ops.pop_back(); };
			size_t pos = 0;
			auto error = [&](cstr reason) { return std::string(reason) + " at character " + std::to_string(pos + 1); };
			auto skipSpace = [&] { while (pos < text.size() && (text[pos] == ' ' || text[pos] == '\t')) ++pos; };
			bool operand = true;
			while (true)
			{
				skipSpace();
				if (pos == text.size()) break;
				const char c = text[pos];
				if (operand)
				{
					if (c == '+' || c == '-')
					{
						if (c == '-') ops.push_back({ Op::Neg, 3 });
						++pos;
						continue;
					}
					if (c == '(') { ops.push_back({ Op::Group, 0 }); ++pos; continue; }
					if ((c >= '0' && c <= '9') || c == '.')
					{
						double value;
						auto number = std::from_chars(text.data() + pos, text.data() + text.size(), value);
						if (number.ec != std::errc() || !std::isfinite(value)) return error("Invalid number");
						pos = number.ptr - text.data();
						Program.push_back({ Op::Number, value });
					}
					else
					{
						const size_t start = pos;
						while (pos < text.size() && text[pos] >= 'a' && text[pos] <= 'z') ++pos;
						const auto name = text.substr(start, pos - start);
						if (name == "t") Program.push_back({ Op::Variable });
						else if (name == "pi") Program.push_back({ Op::Number, Pi });
						else
						{
							static constexpr struct { std::string_view Name; Op Code; int Commas; } functions[] = {
								{ "min", Op::Min, 1 }, { "max", Op::Max, 1 }, { "step", Op::Step, 1 }, { "clamp", Op::Clamp, 2 },
								{ "sin", Op::Sin, 0 }, { "cos", Op::Cos, 0 }, { "sqrt", Op::Sqrt, 0 }, { "abs", Op::Abs, 0 }
							};
							auto fn = std::find_if(std::begin(functions), std::end(functions), [&](auto f) { return name == f.Name; });
							if (fn == std::end(functions)) { pos = start; return error("Expected a number, t or a function"); }
							skipSpace();
							if (pos == text.size() || text[pos] != '(') return error("Expected '('");
							ops.push_back({ fn->Code, 0, fn->Commas });
							++pos;
							continue;
						}
					}
					operand = false;
					continue;
				}
				if (c == ')' || c == ',')
				{
					while (!ops.empty() && ops.back().Priority) emit();
					if (ops.empty()) return error("Unexpected punctuation");
					if (c == ',')
					{
						if (--ops.back().Commas < 0) return error("Unexpected comma");
						operand = true;
					}
					else if (ops.back().Commas != 0) return error("Missing argument");
					else if (ops.back().Code == Op::Group) ops.pop_back();
					else emit();
				}
				else
				{
					Operator op;
					switch (c)
					{
					case '+': op = { Op::Add, 1 }; break;
					case '-': op = { Op::Sub, 1 }; break;
					case '*': op = { Op::Mul, 2 }; break;
					case '/': op = { Op::Div, 2 }; break;
					case '^': op = { Op::Pow, 4 }; break;
					default: return error("Expected an operator such as *");
					}
					while (!ops.empty() && (ops.back().Priority > op.Priority ||
						(ops.back().Priority == op.Priority && c != '^'))) emit();
					ops.push_back(op);
					operand = true;
				}
				++pos;
			}
			if (operand) return error("Expected a value");
			while (!ops.empty())
			{
				if (!ops.back().Priority) return error("Missing ')'");
				emit();
			}

			std::vector<double> stack;
			for (size_t i = 0; i < Samples.size(); ++i)
			{
				const double t = double(i) / (Samples.size() - 1);
				if (!Evaluate(t, Samples[i], stack)) return "Expected a finite result at t = " + std::to_string(t);
			}
			return {};
		}
	};

	struct Curve
	{
		std::string Name, Expression;
		Formula Function;
	};

	struct Library
	{
		static constexpr cstr Path = "interpolation_functions.ini";
		static constexpr cstr Section = "[Curves.v1]";
		std::vector<Curve> Curves = {
			{ "Linear", "t" }, { "Ease In", "t^2" }, { "Ease Out", "1-(1-t)^2" },
			{ "Smooth", "t*t*(3-2*t)" }, { "Sine", "(1-cos(pi*t))/2" }, { "Step", "step(0.5,t)" },
			{ "Half circle", "2*sqrt(t*(1-t))" }
		};
		const size_t Builtins = Curves.size();
		std::string DiskCopy, Warning;

		Library()
		{
			for (auto& curve : Curves)
			{
				auto error = curve.Function.Compile(curve.Expression);
				assert(error.empty());
			}
			if (!File::Exists(Path)) return;
			auto file = File::ReadAllBytes(Path);
			if (!file.Content) { Warning = "Cannot read interpolation_functions.ini."; return; }
			DiskCopy = file.AsString();
			bool header = false;
			ASCII::ForEachLineInMultiLineString(ASCII::TrimPrefix(DiskCopy, "\xEF\xBB\xBF"), false, [&](std::string_view line)
			{
				line = ASCII::Trim(line);
				if (line.empty() || line.front() == ';') return;
				if (line.front() == '[')
				{
					header = line == Section;
					if (!header) Warning = "Unknown section in interpolation_functions.ini.";
					return;
				}
				const auto split = line.find('=');
				if (header && split != line.npos)
				{
					Curve curve{ std::string(ASCII::Trim(line.substr(0, split))), std::string(ASCII::Trim(line.substr(split + 1))) };
					if (NameError(curve.Name, SIZE_MAX).empty() && curve.Function.Compile(curve.Expression).empty())
					{
						Curves.push_back(std::move(curve));
						return;
					}
				}
				Warning = "Invalid entry in interpolation_functions.ini. Repair the file and restart to save changes.";
			});
		}

		std::string NameError(std::string_view name, size_t editing) const
		{
			if (name.empty()) return "Give this function a name.";
			if (name.find_first_of("=;[]\r\n") != name.npos || name.find('\0') != name.npos || name.find("##") != name.npos)
				return "Remove = ; [ ] or ## from the name.";
			for (size_t i = 0; i < Curves.size(); ++i)
				if (i != editing && ASCII::MatchesInsensitive(name, Curves[i].Name)) return "Choose a different name. This one is already used.";
			return {};
		}

		// A null replacement deletes a personal curve. Publish changes only after the file was replaced.
		std::string Save(size_t index, const Curve* replacement)
		{
			if (!Warning.empty()) return Warning;
			if (index < Builtins || (index >= Curves.size() && !(index == SIZE_MAX && replacement))) return "Select a personal function.";
			if (replacement)
			{
				if (auto error = NameError(replacement->Name, index); !error.empty()) return error;
			}
			std::string contents = std::string(Section) + "\n";
			auto append = [&](const Curve& curve) { contents += curve.Name + " = " + curve.Expression + "\n"; };
			for (size_t i = Builtins; i < Curves.size(); ++i)
			{
				if (index != i) append(Curves[i]);
				else if (replacement) append(*replacement);
			}
			if (index == SIZE_MAX) append(*replacement);
			if (File::Exists(Path))
			{
				auto file = File::ReadAllBytes(Path);
				if (!file.Content || file.AsString() != DiskCopy) return "interpolation_functions.ini changed on disk. Restart to reload.";
			}
			else if (!DiskCopy.empty()) return "interpolation_functions.ini was moved. Restart to reload.";
			if (!File::WriteAllBytesAtomically(Path, contents)) return "Cannot write interpolation_functions.ini. Check folder permissions.";
			DiskCopy = std::move(contents);
			if (!replacement) Curves.erase(Curves.begin() + index);
			else if (index == SIZE_MAX) Curves.push_back(*replacement);
			else Curves[index] = *replacement;
			return {};
		}
	};

	struct Point
	{
		size_t Index;
		Beat Position;
		double Before;
		double Progress = 0, After = 0;
	};

	// The selection can contain several note lanes. Keep each item's original
	// index so a sorted preview never changes ownership or moves an event.
	inline std::string Prepare(std::vector<Point>& points)
	{
		std::stable_sort(points.begin(), points.end(), [](const Point& a, const Point& b) { return a.Position < b.Position; });
		if (points.size() < 2 || points.front().Position == points.back().Position)
			return "Select events at two or more different beats.";
		const Beat start = points.front().Position, span = points.back().Position - start;
		for (auto& p : points)
		{
			if ((p.Position == start && p.Before != points.front().Before) ||
				(p.Position == points.back().Position && p.Before != points.back().Before))
				return "Conflicting values at an endpoint. Select a single starting and ending value.";
			p.Progress = (p.Position - start).Ratio(span).BeatsFraction();
			if (!std::isfinite(p.Progress) || p.Progress < 0 || p.Progress > 1) return "Invalid beat position.";
		}
		return {};
	}

	// Only the input t is normalized. A formula can loop, reverse or overshoot.
	inline double ValueAt(double from, double to, double weight)
	{
		if (weight == 0 || from == to) return from;
		if (weight == 1) return to;
		if ((from < 0) != (to < 0)) return (1 - weight) * from + weight * to;
		return from + (to - from) * weight;
	}

	template<typename T>
	std::string Preview(std::vector<Point>& points, const Formula& curve, T from, T to, bool meter,
		T low = (std::numeric_limits<T>::lowest)(), T high = (std::numeric_limits<T>::max)())
	{
		std::vector<double> stack;
		for (auto& p : points)
		{
			double weight;
			if (!curve.Evaluate(p.Progress, weight, stack))
				return "Invalid result at beat " + p.Position.ToString() + " (t = " + std::to_string(p.Progress) + ").";
			double v = ValueAt(from, to, weight);
			if constexpr (std::is_integral_v<T>) v = std::round(v);
			if (!std::isfinite(v) || v < low || v > high)
				return "Value out of range at beat " + p.Position.ToString() + ".";
			p.After = static_cast<T>(v);
			if (meter && p.After == 0) return "A time signature cannot contain zero at beat " + p.Position.ToString() + ".";
		}
		return {};
	}
}
