#pragma once
#include "Narrative/ArchiveCatalog.h"

#include <sstream>
#include <algorithm>
#include <vector>

namespace chrono {
    enum class DocumentKind { Report, Dossier, Journal, Signal, Surveillance, Diagnostic, Achievement };

    inline DocumentKind documentKind(const ArchiveView &v){
        if (const auto *p = intelProfile(v.id)){
            switch (p->kind){
                case TerminalKind::Archive:
                    return DocumentKind::Report;
                case TerminalKind::Personnel:
                    return DocumentKind::Dossier;
                case TerminalKind::Private:
                    return DocumentKind::Journal;
                case TerminalKind::Signal:
                    return DocumentKind::Signal;
                case TerminalKind::Security:
                    return DocumentKind::Surveillance;
                case TerminalKind::Control:
                    return DocumentKind::Diagnostic;
            }
        }
        if (v.id == "personnel.iris" || v.id == "classified.residual" || v.id == "research.signal")
            return DocumentKind::Signal;
        if (v.id.rfind("personnel.", 0) == 0)
            return DocumentKind::Dossier;
        if (v.id == "classified.eileen" || v.id == "classified.previous")
            return DocumentKind::Journal;
        if (v.id.rfind("achievement.", 0) == 0)
            return DocumentKind::Achievement;
        return DocumentKind::Report;
    }

    inline bool physicalDocument(DocumentKind k){
        return k == DocumentKind::Report || k == DocumentKind::Dossier || k == DocumentKind::Journal;
    }

    inline const char *documentTypeName(DocumentKind k){
        switch (k){
            case DocumentKind::Report:
                return "RESEARCH REPORT";
            case DocumentKind::Dossier:
                return "PERSONNEL DOSSIER";
            case DocumentKind::Journal:
                return "PRIVATE NOTES";
            case DocumentKind::Signal:
                return "SIGNAL TRANSCRIPT";
            case DocumentKind::Surveillance:
                return "SECURITY EVENT LOG";
            case DocumentKind::Diagnostic:
                return "CONTROL DIAGNOSTIC";
            case DocumentKind::Achievement:
                return "SERVICE RECORD";
        }
        return "ARCHIVE RECORD";
    }

    inline std::string documentSource(const ArchiveView &v){
        if (const auto *p = intelProfile(v.id))
            return p->chapter == 10 ? "SECTOR H0" + std::to_string(p->stage)
                                    : "SECTOR " + std::to_string(p->chapter) + "-" + std::to_string(p->stage);
        return "AION ARCHIVE";
    }

    // Administrative exports keep their original collection and unlock rules.
    inline bool administrativeRecord(const ArchiveView &v){
        return v.id == "intel.1.5.archive" || v.id == "intel.2.5.arrival" || v.id == "intel.4.5.ward" ||
               v.id == "intel.4.5.archive";
    }

    inline unsigned documentNumber(const ArchiveView &v){
        unsigned index = 0;
        for (const auto &entry : archiveEntries){
            ++index;
            if (v.id == entry.id)
                return index;
        }
        for (const auto &entry : terminalProfiles){
            ++index;
            if (v.id == entry.id)
                return index;
        }
        return 0;
    }

    inline const char *documentPortrait(const ArchiveView &v){
        if (v.id == "personnel.agent")
            return "ui_portrait_agent_zero";
        if (v.id == "personnel.eileen")
            return "ui_portrait_eileen";
        if (v.id == "personnel.iris")
            return "ui_portrait_iris";
        if (v.id == "personnel.mara")
            return "ui_portrait_mara_lin";
        if (v.id == "personnel.vale")
            return "ui_portrait_adrian_vale";
        return nullptr;
    }

    inline std::string documentRole(const ArchiveView &v){
        if (v.id == "personnel.agent")
            return "RESCUE OPERATIVE";
        if (v.id == "personnel.eileen")
            return "COMMUNICATIONS CONTACT";
        if (v.id == "personnel.mara")
            return "FACILITY ENGINEER";
        if (v.id == "personnel.vale")
            return "LEAD RESEARCHER";
        return "IDENTITY NOT VERIFIED";
    }

    struct ArchiveDocument {
            DocumentKind kind;
            std::string heading;
            std::vector<std::vector<std::string>> pages;
    };

    inline ArchiveDocument archiveDocument(const ArchiveView &v){
        ArchiveDocument d{documentKind(v), "RECORD EXTRACT", {}};
        if (!v.unlocked)
            return d;
        auto body = v.text;
        const auto sep = body.find(" | ");
        if (sep != std::string::npos){
            d.heading = body.substr(0, sep);
            body.erase(0, sep + 3);
        }
        // Preserve source words and cap long unbroken tokens on UTF-8 boundaries.
        const std::size_t limit = d.kind == DocumentKind::Dossier  ? 76
                                  : d.kind == DocumentKind::Report ? 64
                                                                   : 72;
        std::vector<std::string> lines;
        std::istringstream words(body);
        std::string word, line;
        while (words >> word){
            if (!line.empty() && line.size() + word.size() + 1 > limit){
                lines.push_back(line);
                line.clear();
            }
            while (word.size() > limit){
                auto n = limit;
                while (n > 0 && (static_cast<unsigned char>(word[n]) & 0xc0) == 0x80)
                    --n;
                if (!n)
                    n = limit;
                lines.push_back(word.substr(0, n));
                word.erase(0, n);
            }
            if (!line.empty())
                line += ' ';
            line += word;
            if (!word.empty() && word.back() == '.' && word.size() > 3 && line.size() > 36){
                lines.push_back(line);
                line.clear();
            }
        }
        if (!line.empty())
            lines.push_back(line);
        constexpr std::size_t rowsPerPage = 6;
        for (std::size_t i = 0; i < lines.size();){
            auto end = std::min(i + rowsPerPage, lines.size());
            // Keep the closing sentence together instead of leaving a one-line page.
            if (lines.size() - end == 1){
                --end;
                while (end > i + 3 && lines[end - 1].back() != '.')
                    --end;
            }
            d.pages.emplace_back(lines.begin() + i, lines.begin() + end);
            i = end;
        }
        if (d.pages.empty())
            d.pages.push_back({});
        return d;
    }
}
