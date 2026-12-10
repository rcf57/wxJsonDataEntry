/*-----------------------------------------------------------------------------
 | Title:       disableif.cpp
 | Purpose:     Evaluates declarative disable_if boolean/comparison expressions.
 |
 | Copyright:   (c) Claudio Fabiano Rossato
 | License:     MIT
 */

#include "internal/disableif.h"
#include "internal/utils.h"

#include <cmath>
#include <memory>
#include <vector>
#include <wx/datetime.h>
#include <wx/log.h>

namespace wxJDE::detail
{
	namespace
	{
		enum class LogicalOperator
		{
			None,
			And,
			Or
		};

		enum class ComparisonOperator
		{
			Eq, // =
			Ne, // <>
			Lt, // <
			Gt, // >
			Le, // <=
			Ge  // >=
		};

		bool IsNullLike(const wxVariant& v)
		{
			if (v.IsNull())
				return true;
			if (v.IsType(wxS("string")) && v.GetString().IsEmpty())
				return true;
			if (v.IsType(wxS("arrstring")) && v.GetArrayString().IsEmpty())
				return true;
			return false;
		}

		bool IsBoolVariant(const wxVariant& v)
		{
			return !v.IsNull() && v.IsType(wxS("bool"));
		}

		bool IsIntegerVariant(const wxVariant& v)
		{
			if (v.IsNull())
				return false;
			const wxString t = v.GetType();
			return t == wxS("long") || t == wxS("int") ||
			       t == wxS("longlong") || t == wxS("ulonglong");
		}

		bool IsFloatVariant(const wxVariant& v)
		{
			return !v.IsNull() && v.IsType(wxS("double"));
		}

		bool IsNumericOrBoolVariant(const wxVariant& v)
		{
			return IsBoolVariant(v) || IsIntegerVariant(v) || IsFloatVariant(v);
		}

		bool TryGetSignedInt64(const wxVariant& v, wxLongLong_t& out)
		{
			if (v.IsType(wxS("bool")))
			{
				out = v.GetBool() ? 1 : 0;
				return true;
			}
			if (v.IsType(wxS("long")) || v.IsType(wxS("int")))
			{
				out = v.GetLong();
				return true;
			}
			if (v.IsType(wxS("longlong")))
			{
				out = v.GetLongLong().GetValue();
				return true;
			}
			if (v.IsType(wxS("ulonglong")))
			{
				const wxULongLong_t u = v.GetULongLong().GetValue();
				if (u <= static_cast<wxULongLong_t>(std::numeric_limits<wxLongLong_t>::max()))
				{
					out = static_cast<wxLongLong_t>(u);
					return true;
				}
				return false;
			}
			return false;
		}

		bool TryGetAsDouble(const wxVariant& v, double& out)
		{
			if (v.IsType(wxS("bool")))
			{
				out = v.GetBool() ? 1.0 : 0.0;
				return true;
			}
			if (v.IsType(wxS("double")))
			{
				out = v.GetDouble();
				return std::isfinite(out);
			}
			if (v.IsType(wxS("long")) || v.IsType(wxS("int")))
			{
				out = static_cast<double>(v.GetLong());
				return true;
			}
			if (v.IsType(wxS("longlong")))
			{
				out = static_cast<double>(v.GetLongLong().GetValue());
				return true;
			}
			if (v.IsType(wxS("ulonglong")))
			{
				out = static_cast<double>(v.GetULongLong().GetValue());
				return true;
			}
			return false;
		}

		wxString VariantToComparableString(const wxVariant& v)
		{
			if (v.IsNull())
				return wxEmptyString;
			if (v.IsType(wxS("arrstring")))
				return wxJoin(v.GetArrayString(), '|', '\0');
			return v.GetString();
		}

		wxVariant ParseLiteral(const wxString& raw)
		{
			const wxString s = TrimCopy(raw);
			const wxString low = s.Lower();

			if (low == wxS("null"))
				return wxVariant(); // Null variant

			if (low == wxS("true"))
				return wxVariant(true);
			if (low == wxS("false"))
				return wxVariant(false);

			if ((s.StartsWith(wxS("\"")) && s.EndsWith(wxS("\"")) && s.Length() >= 2) ||
				(s.StartsWith(wxS("'")) && s.EndsWith(wxS("'")) && s.Length() >= 2))
			{
				return wxVariant(s.Mid(1, s.Length() - 2));
			}

			// Integer literal (decimal or 0x... hex)
			{
				wxLongLong_t iv = 0;
				if (s.ToLongLong(&iv, 0))
					return wxVariant(wxLongLong(iv));
			}

			// Floating-point literal
			{
				double dv = 0.0;
				if (s.ToCDouble(&dv) && std::isfinite(dv))
					return wxVariant(dv);
			}

			// Date literal
			{
				wxDateTime dt;
				if (ParseDate(s, &dt))
					return wxVariant(dt);
			}

			return wxVariant(s);
		}

		bool CompareVariants(const wxVariant& lhs, ComparisonOperator op, const wxVariant& rhs)
		{
			// 1. Null handling (empty string / empty array compares equal to null)
			if (lhs.IsNull() || rhs.IsNull())
			{
				const bool bothNullLike = IsNullLike(lhs) && IsNullLike(rhs);
				if (op == ComparisonOperator::Eq)
					return bothNullLike;
				if (op == ComparisonOperator::Ne)
					return !bothNullLike;
				return false;
			}

			// 2. Numeric / bool comparisons
			if (IsNumericOrBoolVariant(lhs) && IsNumericOrBoolVariant(rhs))
			{
				if (IsBoolVariant(lhs) && IsBoolVariant(rhs))
				{
					const int l = lhs.GetBool() ? 1 : 0;
					const int r = rhs.GetBool() ? 1 : 0;
					switch (op)
					{
						case ComparisonOperator::Eq: return l == r;
						case ComparisonOperator::Ne: return l != r;
						case ComparisonOperator::Lt: return l < r;
						case ComparisonOperator::Gt: return l > r;
						case ComparisonOperator::Le: return l <= r;
						case ComparisonOperator::Ge: return l >= r;
					}
				}

				if (!IsFloatVariant(lhs) && !IsFloatVariant(rhs))
				{
					wxLongLong_t l = 0;
					wxLongLong_t r = 0;
					if (TryGetSignedInt64(lhs, l) && TryGetSignedInt64(rhs, r))
					{
						switch (op)
						{
							case ComparisonOperator::Eq: return l == r;
							case ComparisonOperator::Ne: return l != r;
							case ComparisonOperator::Lt: return l < r;
							case ComparisonOperator::Gt: return l > r;
							case ComparisonOperator::Le: return l <= r;
							case ComparisonOperator::Ge: return l >= r;
						}
					}
					else if (lhs.IsType(wxS("ulonglong")) && rhs.IsType(wxS("ulonglong")))
					{
						const wxULongLong_t lu = lhs.GetULongLong().GetValue();
						const wxULongLong_t ru = rhs.GetULongLong().GetValue();
						switch (op)
						{
							case ComparisonOperator::Eq: return lu == ru;
							case ComparisonOperator::Ne: return lu != ru;
							case ComparisonOperator::Lt: return lu < ru;
							case ComparisonOperator::Gt: return lu > ru;
							case ComparisonOperator::Le: return lu <= ru;
							case ComparisonOperator::Ge: return lu >= ru;
						}
					}
				}

				double ld = 0.0;
				double rd = 0.0;
				if (TryGetAsDouble(lhs, ld) && TryGetAsDouble(rhs, rd))
				{
					switch (op)
					{
						case ComparisonOperator::Eq: return ld == rd;
						case ComparisonOperator::Ne: return ld != rd;
						case ComparisonOperator::Lt: return ld < rd;
						case ComparisonOperator::Gt: return ld > rd;
						case ComparisonOperator::Le: return ld <= rd;
						case ComparisonOperator::Ge: return ld >= rd;
					}
				}
			}

			// 3. DateTime comparisons
			if (lhs.IsType(wxS("datetime")) && rhs.IsType(wxS("datetime")))
			{
				const wxDateTime ldt = lhs.GetDateTime();
				const wxDateTime rdt = rhs.GetDateTime();
				switch (op)
				{
					case ComparisonOperator::Eq: return ldt == rdt;
					case ComparisonOperator::Ne: return ldt != rdt;
					case ComparisonOperator::Lt: return ldt < rdt;
					case ComparisonOperator::Gt: return ldt > rdt;
					case ComparisonOperator::Le: return ldt <= rdt;
					case ComparisonOperator::Ge: return ldt >= rdt;
				}
			}

			// 4. String fallback (including arrstring joined by '|')
			const wxString ls = VariantToComparableString(lhs);
			const wxString rs = VariantToComparableString(rhs);
			const int cmp = ls.Cmp(rs);
			switch (op)
			{
				case ComparisonOperator::Eq: return cmp == 0;
				case ComparisonOperator::Ne: return cmp != 0;
				case ComparisonOperator::Lt: return cmp < 0;
				case ComparisonOperator::Gt: return cmp > 0;
				case ComparisonOperator::Le: return cmp <= 0;
				case ComparisonOperator::Ge: return cmp >= 0;
			}

			return false;
		}

		struct Condition
		{
			wxString lhsRaw;
			bool lhsIsProperty = true;
			ComparisonOperator op = ComparisonOperator::Eq;
			wxString rhsRaw;
			bool rhsIsProperty = false;

			wxVariant ResolveOperand(const wxString& raw, bool isProperty, const PropertyLookupFn& lookup) const
			{
				const wxString trimmed = TrimCopy(raw);
				if (isProperty)
					return lookup ? lookup(trimmed) : wxVariant();
				return ParseLiteral(trimmed);
			}

			bool Evaluate(const PropertyLookupFn& lookup) const
			{
				const wxVariant lhs = ResolveOperand(lhsRaw, lhsIsProperty, lookup);
				const wxVariant rhs = ResolveOperand(rhsRaw, rhsIsProperty, lookup);
				return CompareVariants(lhs, op, rhs);
			}
		};

		struct ExpressionNode
		{
			Condition condition;
			LogicalOperator op = LogicalOperator::None;
			std::unique_ptr<ExpressionNode> left;
			std::unique_ptr<ExpressionNode> right;
			bool isCondition = true;
			bool isNegated = false;

			bool Evaluate(const PropertyLookupFn& lookup) const
			{
				bool val = false;
				if (isCondition)
				{
					val = condition.Evaluate(lookup);
				}
				else
				{
					const bool l = left ? left->Evaluate(lookup) : false;
					if (op == LogicalOperator::And)
						val = l && (right ? right->Evaluate(lookup) : false);
					else if (op == LogicalOperator::Or)
						val = l || (right ? right->Evaluate(lookup) : false);
				}
				return isNegated ? !val : val;
			}
		};

		class Tokenizer
		{
		public:
			explicit Tokenizer(const wxString& expr)
			{
				const wxString s = TrimCopy(expr);
				size_t pos = 0;
				const size_t len = s.Length();

				while (pos < len)
				{
					// Skip whitespace between structural tokens
					while (pos < len && wxIsspace(s[pos]))
						++pos;
					if (pos >= len)
						break;

					if (pos + 1 < len && (s.Mid(pos, 2) == wxS("&&") || s.Mid(pos, 2) == wxS("||")))
					{
						m_tokens.push_back(s.Mid(pos, 2));
						pos += 2;
					}
					else if (s[pos] == '(' || s[pos] == ')' || s[pos] == '!')
					{
						m_tokens.push_back(wxString(s[pos]));
						++pos;
					}
					else
					{
						const size_t start = pos;
						wxUniChar quoteChar = 0;

						while (pos < len)
						{
							const wxUniChar ch = s[pos];
							if (quoteChar != 0)
							{
								if (ch == '\\' && pos + 1 < len)
								{
									pos += 2;
									continue;
								}
								if (ch == quoteChar)
									quoteChar = 0;
								++pos;
								continue;
							}

							if (ch == '"' || ch == '\'')
							{
								quoteChar = ch;
								++pos;
								continue;
							}

							if ((pos + 1 < len && (s.Mid(pos, 2) == wxS("&&") || s.Mid(pos, 2) == wxS("||"))) ||
								ch == '(' || ch == ')' || ch == '!')
							{
								break;
							}

							++pos;
						}

						const wxString tok = TrimCopy(s.Mid(start, pos - start));
						if (!tok.IsEmpty())
							m_tokens.push_back(tok);
					}
				}
			}

			bool HasNext() const { return m_index < m_tokens.size(); }
			const wxString& Peek() const { return m_tokens[m_index]; }
			wxString Next() { return m_tokens[m_index++]; }

		private:
			std::vector<wxString> m_tokens;
			size_t m_index = 0;
		};

		bool DetermineIsProperty(const wxString& rawSegment)
		{
			const wxString trimmed = TrimCopy(rawSegment);
			if (trimmed.IsEmpty())
				return false;

			if ((trimmed.StartsWith(wxS("\"")) && trimmed.EndsWith(wxS("\""))) ||
				(trimmed.StartsWith(wxS("'")) && trimmed.EndsWith(wxS("'"))))
			{
				return false;
			}

			const wxString low = trimmed.Lower();
			if (low == wxS("null") || low == wxS("true") || low == wxS("false"))
				return false;

			if (IsNumber(trimmed) || ParseDate(trimmed))
				return false;

			if (trimmed.Contains(wxS("/")))
				return true;

			return IsLabel(trimmed);
		}

		size_t FindOperatorOutsideQuotes(const wxString& s, const wxString& op)
		{
			wxUniChar quoteChar = 0;
			const size_t len = s.Length();
			const size_t opLen = op.Length();

			for (size_t i = 0; i + opLen <= len; ++i)
			{
				const wxUniChar ch = s[i];
				if (quoteChar != 0)
				{
					if (ch == '\\' && i + 1 < len)
					{
						++i;
						continue;
					}
					if (ch == quoteChar)
						quoteChar = 0;
					continue;
				}

				if (ch == '"' || ch == '\'')
				{
					quoteChar = ch;
					continue;
				}

				if (s.Mid(i, opLen) == op)
					return i;
			}

			return wxString::npos;
		}

		ComparisonOperator ToComparisonOperator(const wxString& opStr)
		{
			if (opStr == wxS("="))  return ComparisonOperator::Eq;
			if (opStr == wxS("<>")) return ComparisonOperator::Ne;
			if (opStr == wxS("<"))  return ComparisonOperator::Lt;
			if (opStr == wxS(">"))  return ComparisonOperator::Gt;
			if (opStr == wxS("<=")) return ComparisonOperator::Le;
			if (opStr == wxS(">=")) return ComparisonOperator::Ge;
			return ComparisonOperator::Eq;
		}

		Condition ParseSingleCondition(const wxString& conditionStr)
		{
			Condition cond;
			const wxString s = TrimCopy(conditionStr);

			static const wxString operators[] = {
				wxS("<>"), wxS("<="), wxS(">="), wxS("="), wxS("<"), wxS(">")
			};

			size_t opPos = wxString::npos;
			wxString opStr;

			for (const auto& op : operators)
			{
				opPos = FindOperatorOutsideQuotes(s, op);
				if (opPos != wxString::npos)
				{
					opStr = op;
					break;
				}
			}

			if (opPos == wxString::npos)
			{
				// Implicit boolean property (e.g. "page/enabled" or "!page/enabled")
				cond.lhsRaw = s;
				cond.lhsIsProperty = true;
				cond.op = ComparisonOperator::Eq;
				cond.rhsRaw = wxS("true");
				cond.rhsIsProperty = false;
				return cond;
			}

			const wxString lhsRaw = s.Left(opPos);
			const wxString rhsRaw = s.Mid(opPos + opStr.Length());

			cond.op = ToComparisonOperator(opStr);
			cond.lhsRaw = TrimCopy(lhsRaw);
			cond.lhsIsProperty = DetermineIsProperty(lhsRaw);
			cond.rhsRaw = TrimCopy(rhsRaw);
			cond.rhsIsProperty = DetermineIsProperty(rhsRaw);

			return cond;
		}

		std::unique_ptr<ExpressionNode> ParseExpression(Tokenizer& tz);
		std::unique_ptr<ExpressionNode> ParseTerm(Tokenizer& tz);
		std::unique_ptr<ExpressionNode> ParseNotFactor(Tokenizer& tz);
		std::unique_ptr<ExpressionNode> ParseFactor(Tokenizer& tz);

		std::unique_ptr<ExpressionNode> ParseExpression(Tokenizer& tz)
		{
			auto node = ParseTerm(tz);
			while (tz.HasNext() && tz.Peek() == wxS("||"))
			{
				tz.Next();
				auto right = ParseTerm(tz);
				auto parent = std::make_unique<ExpressionNode>();
				parent->isCondition = false;
				parent->op = LogicalOperator::Or;
				parent->left = std::move(node);
				parent->right = std::move(right);
				node = std::move(parent);
			}
			return node;
		}

		std::unique_ptr<ExpressionNode> ParseTerm(Tokenizer& tz)
		{
			auto node = ParseNotFactor(tz);
			while (tz.HasNext() && tz.Peek() == wxS("&&"))
			{
				tz.Next();
				auto right = ParseNotFactor(tz);
				auto parent = std::make_unique<ExpressionNode>();
				parent->isCondition = false;
				parent->op = LogicalOperator::And;
				parent->left = std::move(node);
				parent->right = std::move(right);
				node = std::move(parent);
			}
			return node;
		}

		std::unique_ptr<ExpressionNode> ParseNotFactor(Tokenizer& tz)
		{
			if (tz.HasNext() && tz.Peek() == wxS("!"))
			{
				tz.Next();
				auto node = ParseNotFactor(tz);
				if (node)
					node->isNegated = !node->isNegated;
				return node;
			}
			return ParseFactor(tz);
		}

		std::unique_ptr<ExpressionNode> ParseFactor(Tokenizer& tz)
		{
			if (!tz.HasNext())
				return nullptr;

			if (tz.Peek() == wxS("("))
			{
				tz.Next();
				auto node = ParseExpression(tz);
				if (tz.HasNext() && tz.Peek() == wxS(")"))
					tz.Next();
				else
					wxLogWarning(wxS("wxJDE: missing closing ')' in disable_if expression."));
				return node;
			}

			auto node = std::make_unique<ExpressionNode>();
			node->isCondition = true;
			node->condition = ParseSingleCondition(tz.Next());
			return node;
		}
	}

	bool EvaluateDisableIf(const wxString& expr, const PropertyLookupFn& lookup)
	{
		if (TrimCopy(expr).IsEmpty())
			return false;

		Tokenizer tz(expr);
		if (!tz.HasNext())
			return false;

		const auto root = ParseExpression(tz);
		return root ? root->Evaluate(lookup) : false;
	}
}
