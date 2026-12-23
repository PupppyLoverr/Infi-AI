package com.nexiloop.nexios.apps.calc

import java.math.BigDecimal
import java.math.MathContext
import java.math.RoundingMode
import kotlin.math.PI
import kotlin.math.abs

/**
 * Expression evaluator for the calculator. Grammar, loosest first:
 * sum: product (('+'|'−') product)*; product: unary (('×'|'÷') unary | implicit unary)*;
 * unary: '−' unary | power; power: postfix ('^' unary)?; postfix: atom ('!'|'%'|'²')*.
 */
object Calc {
    class Error(message: String) : Exception(message)

    val functions = listOf("sin", "cos", "tan", "asin", "acos", "atan", "ln", "log", "√")

    fun eval(expr: String, degrees: Boolean): Double {
        val p = Parser(expr.replace(" ", ""), degrees)
        val v = p.sum()
        if (p.i < p.s.length) throw Error("Unexpected ${p.s[p.i]}")
        if (v.isNaN()) throw Error("Not defined")
        if (v.isInfinite()) throw Error("Too large")
        return v
    }

    /** Closes any brackets left open so a half-typed expression can still be previewed. */
    fun balanced(expr: String): String {
        val open = expr.count { it == '(' } - expr.count { it == ')' }
        return if (open > 0) expr + ")".repeat(open) else expr
    }

    fun format(v: Double): String {
        if (v == 0.0) return "0"
        val a = abs(v)
        val bd = BigDecimal(v).round(MathContext(12, RoundingMode.HALF_EVEN))
        if (a >= 1e12 || a < 1e-9) {
            val s = "%.8E".format(bd)
            val (m, e) = s.split('E')
            return m.trimEnd('0').trimEnd('.') + "E" + e.toInt()
        }
        val plain = bd.stripTrailingZeros().toPlainString()
        val neg = plain.startsWith("-")
        val body = plain.removePrefix("-")
        val whole = body.substringBefore('.')
        val frac = body.substringAfter('.', "")
        val grouped = whole.reversed().chunked(3).joinToString(",").reversed()
        return (if (neg) "−" else "") + grouped + (if (frac.isEmpty()) "" else ".$frac")
    }

    private class Parser(val s: String, val degrees: Boolean) {
        var i = 0

        private fun peek(): Char = if (i < s.length) s[i] else '\u0000'
        private fun eat(c: Char): Boolean = if (peek() == c) { i++; true } else false

        fun sum(): Double {
            var v = product()
            while (true) {
                v = when {
                    eat('+') -> v + product()
                    eat('−') || eat('-') -> v - product()
                    else -> return v
                }
            }
        }

        private fun product(): Double {
            var v = unary()
            while (true) {
                val c = peek()
                v = when {
                    eat('×') || eat('*') -> v * unary()
                    eat('÷') || eat('/') -> {
                        val d = unary()
                        if (d == 0.0) throw Error("Can't divide by zero")
                        v / d
                    }
                    // 2π, 3(4+1), 2sin(30)
                    c == '(' || c == 'π' || c == 'e' || c == '√' || c.isLetter() -> v * unary()
                    else -> return v
                }
            }
        }

        private fun unary(): Double = if (eat('−') || eat('-')) -unary() else { eat('+'); power() }

        private fun power(): Double {
            val base = postfix()
            return if (eat('^')) Math.pow(base, unary()) else base
        }

        private fun postfix(): Double {
            var v = atom()
            while (true) {
                v = when {
                    eat('!') -> factorial(v)
                    eat('%') -> v / 100.0
                    eat('²') -> v * v
                    else -> return v
                }
            }
        }

        private fun factorial(v: Double): Double {
            if (v < 0 || v != Math.floor(v)) throw Error("Factorial needs a whole number")
            if (v > 170) throw Error("Too large")
            var r = 1.0
            for (k in 2..v.toInt()) r *= k
            return r
        }

        private fun atom(): Double {
            if (eat('(')) {
                val v = sum()
                if (!eat(')')) throw Error("Missing )")
                return v
            }
            if (eat('π')) return PI
            functions.firstOrNull { s.startsWith(it, i) }?.let { f ->
                i += f.length
                val arg = if (eat('(')) sum().also { if (!eat(')')) throw Error("Missing )") } else unary()
                return apply(f, arg)
            }
            if (eat('e')) return Math.E
            val start = i
            while (peek().isDigit() || peek() == '.') i++
            if (peek() == 'E' && i > start) {
                i++
                if (peek() == '−' || peek() == '-' || peek() == '+') i++
                while (peek().isDigit()) i++
            }
            if (i == start) throw Error(if (i >= s.length) "Incomplete" else "Unexpected ${s[i]}")
            return s.substring(start, i).replace('−', '-').toDoubleOrNull() ?: throw Error("Bad number")
        }

        private fun apply(f: String, x: Double): Double {
            val rad = if (degrees) Math.toRadians(x) else x
            fun out(r: Double) = if (degrees) Math.toDegrees(r) else r
            fun clean(r: Double) = if (abs(r) < 1e-15) 0.0 else r
            return when (f) {
                "sin" -> clean(Math.sin(rad))
                "cos" -> clean(Math.cos(rad))
                "tan" -> {
                    if (abs(Math.cos(rad)) < 1e-15) throw Error("Not defined")
                    clean(Math.tan(rad))
                }
                "asin" -> out(Math.asin(x))
                "acos" -> out(Math.acos(x))
                "atan" -> out(Math.atan(x))
                "ln" -> if (x <= 0) throw Error("Not defined") else Math.log(x)
                "log" -> if (x <= 0) throw Error("Not defined") else Math.log10(x)
                else -> if (x < 0) throw Error("Not defined") else Math.sqrt(x)
            }
        }
    }
}
