package com.ptagliav.stemsplit

import android.graphics.Color
import android.graphics.Paint
import android.graphics.pdf.PdfDocument
import java.io.File
import java.io.FileOutputStream

object ScorePdfExporter {
    fun exportToPdf(
        outFile: File,
        songTitle: String,
        stemName: String,
        stemIndex: Int,
        scoreData: IntArray
    ): Boolean {
        return try {
            val total16 = scoreData.size / 8
            if (total16 <= 0) return false
            val totalBars = ((total16 + 15) / 16).coerceAtLeast(1)

            val doc = PdfDocument()
            val pageW = 842 // A4 Landscape
            val pageH = 595
            val systemsPerPage = 3
            val barsPerSystem = 4
            val barsPerPage = systemsPerPage * barsPerSystem
            val numPages = ((totalBars + barsPerPage - 1) / barsPerPage).coerceAtLeast(1)

            val titlePaint = Paint().apply { color = Color.BLACK; textSize = 16f; isFakeBoldText = true; isAntiAlias = true }
            val linePaint = Paint().apply { color = Color.DKGRAY; strokeWidth = 1.2f }
            val barPaint = Paint().apply { color = Color.BLACK; strokeWidth = 1.6f }
            val notePaint = Paint().apply { color = Color.BLACK; style = Paint.Style.FILL; isAntiAlias = true }
            val hollowPaint = Paint().apply { color = Color.BLACK; style = Paint.Style.STROKE; strokeWidth = 1.5f; isAntiAlias = true }
            val tabPaint = Paint().apply { color = Color.BLACK; textSize = 9f; isFakeBoldText = true; textAlign = Paint.Align.CENTER; isAntiAlias = true }

            val hasTab = (stemIndex == 1 || stemIndex == 4)
            val isDrums = (stemIndex == 0)

            for (p in 0 until numPages) {
                val pageInfo = PdfDocument.PageInfo.Builder(pageW, pageH, p + 1).create()
                val page = doc.startPage(pageInfo)
                val canvas = page.canvas
                canvas.drawColor(Color.WHITE)

                canvas.drawText("$songTitle - $stemName (Pag. ${p + 1}/$numPages)", 36f, 32f, titlePaint)

                for (sys in 0 until systemsPerPage) {
                    val startBar = p * barsPerPage + sys * barsPerSystem
                    if (startBar >= totalBars) break

                    val topY = 65f + sys * 168f
                    val gap = 7.5f
                    val leftX = 42f
                    val sysW = pageW - 78f

                    for (r in 0 until 5) {
                        val y = topY + r * gap
                        canvas.drawLine(leftX, y, leftX + sysW, y, linePaint)
                    }
                    if (hasTab) {
                        val strings = if (stemIndex == 1) 4 else 6
                        val tabTop = topY + 52f
                        for (s in 0 until strings) {
                            val y = tabTop + s * 9f
                            canvas.drawLine(leftX, y, leftX + sysW, y, linePaint)
                        }
                    }

                    val stepW = sysW / 64f
                    for (b in 0..4) {
                        val bx = leftX + b * 16 * stepW
                        val endY = if (hasTab) topY + 52f + (if (stemIndex == 1) 3 else 5) * 9f else topY + 4 * gap
                        canvas.drawLine(bx, topY, bx, endY, barPaint)
                    }

                    val midY = topY + 2 * gap
                    for (k in 0 until 64) {
                        val idx = startBar * 16 + k
                        if (idx >= total16) break
                        val base = idx * 8
                        if (scoreData[base + 0] != 1) continue
                        val dur = scoreData[base + 1].coerceAtLeast(1)
                        val step1 = scoreData[base + 2]
                        val tabStr = scoreData[base + 4]
                        val tabFret = scoreData[base + 5]
                        val midi = scoreData[base + 7]
                        val nx = leftX + (k + 0.5f) * stepW

                        if (isDrums) {
                            if (step1 == 1) canvas.drawCircle(nx, topY + 3.5f * gap, 3.5f, notePaint)
                            if (scoreData[base + 3] == 1) canvas.drawCircle(nx, topY + 1.5f * gap, 3.5f, notePaint)
                            if (tabStr == 1) {
                                val hy = topY - 0.5f * gap
                                canvas.drawLine(nx - 3f, hy - 3f, nx + 3f, hy + 3f, barPaint)
                                canvas.drawLine(nx - 3f, hy + 3f, nx + 3f, hy - 3f, barPaint)
                            }
                        } else if (midi > 0) {
                            val ny = midY - step1 * (gap * 0.5f)
                            if (dur >= 8) canvas.drawCircle(nx, ny, 3.8f, hollowPaint)
                            else canvas.drawCircle(nx, ny, 3.8f, notePaint)
                            if (dur < 16) {
                                if (step1 < 0) canvas.drawLine(nx + 3.5f, ny, nx + 3.5f, ny - 18f, linePaint)
                                else canvas.drawLine(nx - 3.5f, ny, nx - 3.5f, ny + 18f, linePaint)
                            }
                            if (hasTab && tabStr > 0) {
                                val sy = topY + 52f + (tabStr - 1) * 9f
                                canvas.drawText(tabFret.toString(), nx, sy + 3f, tabPaint)
                            }
                        }
                    }
                }
                doc.finishPage(page)
            }

            FileOutputStream(outFile).use { doc.writeTo(it) }
            doc.close()
            true
        } catch (_: Exception) {
            false
        }
    }
}
