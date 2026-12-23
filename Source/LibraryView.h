#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UIColours.h"
#include "UIFont.h"
#include "VoiceLibrary.h"
#include "LibraryOrganizer.h"
#include "AppSettings.h"
#include "Lang.h"

// Library ページ: バンク（左）・音色の一覧（中央）・絞り込み（右）。AD-6 の LibraryView.h と同じ形。
// 音色をクリック（または上下キー）で読み込む。編集中の音色があれば、下に確認を出す
class LibraryView final : public juce::Component
{
public:
    std::function<void (const juce::File&)> onChoose;  // 音色が選ばれた（読み込みは呼び出し側で）
    std::function<juce::File()> getCurrentFile;        // 今鳴っている音色のファイル
    std::function<VoiceFile::Info()> getCurrentInfo;   // 今鳴っている音色の情報（一覧で何も選んでいないときに出す）
    std::function<bool()> isCurrentModified;
    std::function<void()> onConfirmSave, onConfirmDiscard, onConfirmCancel;
    std::function<void (const juce::String&)> onStatus;  // フォルダーの変更など

    LibraryView() : bankModel (*this), tableModel (*this)
    {
        bankList.setModel (&bankModel);
        bankList.setRowHeight (24);
        bankList.setColour (juce::ListBox::backgroundColourId, juce::Colours::white);
        bankList.setWantsKeyboardFocus (false);
        addAndMakeVisible (bankList);

        auto& header = table.getHeader();
        header.addColumn ("Name", (int) VoiceLibrary::SortColumn::name, 200, 80, -1, juce::TableHeaderComponent::defaultFlags);
        header.addColumn ("Category", (int) VoiceLibrary::SortColumn::category, 90, 60, -1, juce::TableHeaderComponent::defaultFlags);
        header.addColumn ("Tags", (int) VoiceLibrary::SortColumn::tags, 200, 60, -1, juce::TableHeaderComponent::defaultFlags);
        header.addColumn ("Bank", (int) VoiceLibrary::SortColumn::bank, 100, 60, -1, juce::TableHeaderComponent::defaultFlags);
        header.addColumn ("Modified", (int) VoiceLibrary::SortColumn::modified, 90, 60, -1, juce::TableHeaderComponent::defaultFlags);
        header.setSortColumnId ((int) VoiceLibrary::SortColumn::name, true);
        header.setStretchToFitActive (true);  // 列を一覧の幅に合わせる（横スクロールなし）
        header.setColour (juce::TableHeaderComponent::backgroundColourId, UIColours::panel);
        header.setColour (juce::TableHeaderComponent::textColourId, UIColours::textDim);
        header.setColour (juce::TableHeaderComponent::outlineColourId, UIColours::panelEdge);
        header.setColour (juce::TableHeaderComponent::highlightColourId, UIColours::panelEdge);
        table.setModel (&tableModel);
        table.setRowHeight (22);
        table.setColour (juce::ListBox::backgroundColourId, juce::Colours::white);
        table.setWantsKeyboardFocus (false);
        table.getViewport()->setScrollBarsShown (true, false);  // 列は幅に合わせるので横のスクロールバーは出さない
        addAndMakeVisible (table);

        searchBox.setColour (juce::TextEditor::backgroundColourId, juce::Colours::white);
        searchBox.setColour (juce::TextEditor::textColourId, UIColours::text);
        searchBox.setColour (juce::TextEditor::outlineColourId, UIColours::panelEdge);
        searchBox.setFont (uiFont (13.0f));
        searchBox.onTextChange = [this] { filter.text = searchBox.getText(); applyFilter(); };
        searchBox.onEscapeKey = [this] { searchBox.setText ({}); unfocusAllComponents(); };
        searchBox.onReturnKey = [this] { unfocusAllComponents(); };
        addAndMakeVisible (searchBox);

        for (const auto& c : VoiceFile::categories())
            categoryButtons.push_back (makeToggle (c, [this] { updateFilterFromButtons(); }));
        tagViewport.setViewedComponent (&tagHolder, false);
        tagViewport.setScrollBarsShown (true, false);
        tagViewport.setScrollBarThickness (8);
        addAndMakeVisible (tagViewport);

        for (auto* b : { &clearButton, &openFolderButton, &rescanButton, &changeFolderButton, &organizeButton,
                         &confirmSave, &confirmDiscard, &confirmCancel })
        {
            b->setColour (juce::TextButton::buttonColourId, UIColours::background);
            b->setWantsKeyboardFocus (false);
        }
        for (auto* b : { &clearButton, &openFolderButton, &rescanButton, &changeFolderButton, &organizeButton })
            addAndMakeVisible (*b);
        changeFolderButton.onClick = [this] { showFolderMenu(); };
        rescanButton.onClick = [this] { rescan(); };
        organizeButton.onClick = [this] { setOrganizing (true); };
        organizer.onClose = [this] { setOrganizing (false); };
        addChildComponent (organizer);
        clearButton.onClick = [this] { clearFilter(); };
        openFolderButton.onClick = []
        {
            const auto root = VoiceFile::defaultFolder();
            root.createDirectory();
            root.startAsProcess();
        };

        for (auto* b : { &confirmSave, &confirmDiscard, &confirmCancel })
            confirmBar.addAndMakeVisible (*b);
        addChildComponent (confirmBar);
        confirmSave.onClick = [this] { if (onConfirmSave) onConfirmSave(); };
        confirmDiscard.onClick = [this] { if (onConfirmDiscard) onConfirmDiscard(); };
        confirmCancel.onClick = [this] { if (onConfirmCancel) onConfirmCancel(); };
        applyLanguage();
    }

    // 文言を今の言語に入れ直す（最初と、切り替えたとき）。ボタンと列の名前は英語のまま
    void applyLanguage()
    {
        using Lang::tr;
        searchBox.applyFontToAllText (sentenceFont (13.0f));
        searchBox.setTextToShowWhenEmpty (tr ("検索（名前、メモ）", "Search (name, comment)"), UIColours::textDim);
        changeFolderButton.setTooltip (tr ("音色のフォルダーを選ぶ、または初めの場所に戻す", "Choose the voice folder, or go back to the default"));
        rescanButton.setTooltip (tr ("フォルダーを読み直す（エクスプローラーで動かしたファイルを反映）", "Read the folder again (picks up changes made in Explorer)"));
        organizeButton.setTooltip (tr ("2 列の整理画面: バンクの間の移動とコピー、タグのまとめ付け、タグの一覧の編集",
                                       "Two-column organizer: move or copy between banks, set tags in bulk, manage the tag list"));
        clearButton.setTooltip (tr ("絞り込みと検索を全部外す", "Clear the search and every filter"));
        confirmSave.setButtonText (tr ("保存して読み込む", "Save, then Load"));
        confirmDiscard.setButtonText (tr ("保存せず読み込む", "Discard and Load"));
        confirmCancel.setButtonText (tr ("キャンセル", "Cancel"));
        if (isConfirmShowing())
            showConfirm (confirmName);
        organizer.applyLanguage();
        resized();  // 右の見出しの文字
        repaint();
    }

    ~LibraryView() override
    {
        bankList.setModel (nullptr);
        table.setModel (nullptr);
    }

    // フォルダーを読み直す（選んでいるバンクと絞り込みは残す）
    void rescan()
    {
        contents = VoiceLibrary::scan (VoiceFile::defaultFolder());
        if (! filter.allBanks && filter.bank.isNotEmpty() && ! contents.banks.contains (filter.bank))
            filter.allBanks = true;
        rebuildTagButtons();
        bankList.updateContent();
        bankList.repaint();
        applyFilter();
        openFolderButton.setTooltip (VoiceFile::defaultFolder().getFullPathName());
        repaint();
    }

    // 音色のフォルダーを変える（空のファイルで既定に戻す）。選んだら一覧を読み直す
    bool setVoiceFolder (const juce::File& dir)
    {
        if (dir != juce::File() && ! dir.isDirectory())
            return false;
        const bool standard = dir == juce::File() || dir == VoiceFile::standardFolder();
        if (! AppSettings::setVoiceFolder (standard ? juce::File() : dir))
            return false;
        filter.allBanks = true;
        filter.bank.clear();
        rescan();
        if (isOrganizing())
            organizer.rescan();
        if (onStatus)
            onStatus (Lang::tr ("音色のフォルダー: ", "Voice folder: ") + VoiceFile::defaultFolder().getFullPathName());
        return true;
    }

    // 「Change Folder」のメニュー
    void showFolderMenu()
    {
        juce::PopupMenu m;
        m.addItem (1, Lang::tr ("フォルダーを選ぶ...", "Choose Folder..."));
        m.addItem (2, Lang::tr ("初めの場所に戻す  (", "Back to Default  (") + VoiceFile::standardFolder().getFullPathName() + ")", VoiceFile::chosenFolder() != juce::File());
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&changeFolderButton),
                         [safe = juce::Component::SafePointer<LibraryView> (this)] (int id)
        {
            if (safe == nullptr)
                return;
            if (id == 1)
                safe->chooseVoiceFolder();
            else if (id == 2)
                safe->setVoiceFolder ({});
        });
    }

    void chooseVoiceFolder()
    {
        folderChooser = std::make_unique<juce::FileChooser> (Lang::tr ("音色のフォルダーを選ぶ", "Choose the voice folder"), VoiceFile::defaultFolder());
        folderChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                    [this] (const juce::FileChooser& fc)
        {
            const auto dir = fc.getResult();
            if (dir.isDirectory())
                setVoiceFolder (dir);
        });
    }

    // 一覧の上に出すフォルダーの表示（既定の場所なら空）
    juce::String folderCaption() const
    {
        const auto chosen = VoiceFile::chosenFolder();
        if (chosen == juce::File() || VoiceFile::folderOverride() != juce::File())
            return {};
        if (! chosen.isDirectory())
            return Lang::tr ("選んだフォルダーが見つからないため、初めの場所を使っています: ", "Chosen folder not found, using default: ") + VoiceFile::standardFolder().getFullPathName();
        return chosen.getFullPathName();
    }

    // 上下キー: 前後の音色を選ぶ（読み込みは onChoose）
    void moveSelection (int delta)
    {
        if (shown.empty() || isOrganizing())
            return;
        int row = table.getSelectedRow();
        row = row < 0 ? (delta > 0 ? 0 : (int) shown.size() - 1) : juce::jlimit (0, (int) shown.size() - 1, row + delta);
        if (row != table.getSelectedRow())
        {
            table.selectRow (row);
            table.scrollToEnsureRowIsOnscreen (row);
        }
    }

    // 今鳴っている音色の行を選んだ状態にする（読み込みはしない）
    void selectCurrent()
    {
        const juce::ScopedValueSetter<bool> svs (ignoreSelection, true);
        const auto current = getCurrentFile ? getCurrentFile() : juce::File();
        for (size_t i = 0; i < shown.size(); ++i)
            if (shown[i]->file == current)
            {
                table.selectRow ((int) i);
                table.repaint();
                return;
            }
        table.deselectAllRows();
        table.repaint();
    }

    void showConfirm (const juce::String& voiceName)
    {
        confirmName = voiceName;
        confirmBar.text = Lang::tr ("音色「", "The voice \"") + voiceName + Lang::tr ("」は保存されていません", "\" has unsaved changes");
        confirmBar.setVisible (true);
        confirmBar.toFront (false);
        confirmBar.repaint();
    }

    void hideConfirm()
    {
        confirmBar.text.clear();
        confirmBar.setVisible (false);
    }

    bool isConfirmShowing() const { return confirmBar.isVisible(); }

    // 整理画面（一覧の上に重ねる）
    void setOrganizing (bool on)
    {
        hideConfirm();
        organizer.setBounds (getLocalBounds());
        organizer.setVisible (on);
        if (on)
            organizer.toFront (false);
        else
            rescan();
    }
    bool isOrganizing() const { return organizer.isVisible(); }
    LibraryOrganizer& getOrganizer() { return organizer; }

    // 確認用ツール向け
    const VoiceLibrary::Contents& getContents() const { return contents; }
    int getNumShown() const { return (int) shown.size(); }
    juce::String getShownName (int row) const { return juce::isPositiveAndBelow (row, (int) shown.size()) ? shown[(size_t) row]->info.name : juce::String(); }
    void setSearchText (const juce::String& s)  // 入力欄の知らせは後から届くので、絞り込みはここですぐ行う
    {
        searchBox.setText (s, juce::dontSendNotification);
        filter.text = s;
        applyFilter();
    }

    void visibilityChanged() override
    {
        if (isVisible())
        {
            rescan();
            if (isOrganizing())
                organizer.rescan();
        }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        for (auto r : { bankPanel, listPanel, filterPanel })
        {
            g.setColour (panel);
            g.fillRoundedRectangle (r.toFloat(), 10.0f);
            g.setColour (panelEdge);
            g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
        }
        g.setColour (textDim);
        g.setFont (uiFont (12.0f, juce::Font::bold));
        g.drawText ("BANK", bankPanel.withTrimmedLeft (10).removeFromTop (26), juce::Justification::centredLeft);
        g.drawText ("VOICES", listPanel.withTrimmedLeft (10).removeFromTop (26), juce::Justification::centredLeft);
        g.drawText ("FILTER", filterPanel.withTrimmedLeft (10).removeFromTop (26), juce::Justification::centredLeft);

        g.setFont (sentenceFont (11.0f));
        g.drawText (juce::String ((int) shown.size()) + " / " + juce::String ((int) contents.entries.size())
                        + (contents.unreadable <= 0 ? juce::String() : "  (" + Lang::tr ("読めないファイル ", "unreadable: ") + juce::String (contents.unreadable) + ")")
                        + (contents.truncated ? Lang::tr ("  (多すぎるため一部だけ表示)", "  (folder too large, partly shown)") : juce::String()),
                    listPanel.reduced (10, 0).removeFromTop (26), juce::Justification::centredRight);
        if (const auto caption = folderCaption(); caption.isNotEmpty())
        {
            // VOICES の右、数の左に、選んだフォルダー（長ければ末尾を省く）
            g.setColour (VoiceFile::chosenFolder().isDirectory() ? textDim : accent);
            g.drawFittedText (caption, listPanel.reduced (10, 0).removeFromTop (26).withTrimmedLeft (64).withTrimmedRight (110),
                              juce::Justification::centredLeft, 1, 1.0f);
        }
        g.setFont (sentenceFont (12.0f));
        for (const auto& [r, s] : sectionLabels)
            g.drawText (s, r, juce::Justification::centredLeft);

        // 選択中の音色の詳しい情報。一覧で何も選んでいなければ、今鳴っている音色の情報
        const auto* e = selectedEntry();
        if (e != nullptr || getCurrentInfo)
        {
            const auto info = e != nullptr ? e->info : getCurrentInfo();
            const auto file = e != nullptr ? e->file : (getCurrentFile ? getCurrentFile() : juce::File());
            const bool modified = e == nullptr && isCurrentModified && isCurrentModified();
            auto r = detailBounds;
            g.setColour (text);
            g.setFont (uiFont (13.0f, juce::Font::bold));
            g.drawText ((e == nullptr ? Lang::tr ("今の音色: ", "Current voice: ") : juce::String()) + info.name + (modified ? " *" : "")
                            + (info.category.isNotEmpty() ? "   [" + info.category + "]" : juce::String()),
                        r.removeFromTop (18), juce::Justification::centredLeft);
            g.setFont (Lang::isJapanese() ? sentenceFont (11.0f) : uiFont (12.0f));
            g.setColour (textDim);
            if (info.comment.isNotEmpty())
                g.drawFittedText (info.comment, r.removeFromTop (30), juce::Justification::topLeft, 2, 1.0f);
            if (! info.tags.isEmpty())
                g.drawText (Lang::tr ("タグ: ", "Tags: ") + info.tags.joinIntoString (", "), r.removeFromTop (15), juce::Justification::centredLeft);
            g.drawText (file == juce::File() ? Lang::tr ("ファイルなし（保存すると一覧に出ます）", "No file (save it to add it to the list)")
                                             : (file.isAChildOf (VoiceFile::defaultFolder()) ? file.getRelativePathFrom (VoiceFile::defaultFolder())
                                                                                            : file.getFullPathName()),
                        r.removeFromTop (15), juce::Justification::centredLeft);
            if (e == nullptr)
            {
                g.setColour (textDim.withAlpha (0.7f));
                g.drawText (Lang::tr ("一覧の音色をクリックすると読み込みます", "Click a voice in the list to load it"), detailBounds, juce::Justification::bottomRight);
            }
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        bankPanel = r.removeFromLeft (190);
        r.removeFromLeft (8);
        filterPanel = r.removeFromRight (320);
        r.removeFromRight (8);
        listPanel = r;
        sectionLabels.clear();

        auto b = bankPanel.reduced (8, 6);
        auto titleRow = b.removeFromTop (22).withTrimmedBottom (2);
        organizeButton.setBounds (titleRow.removeFromRight (72));
        auto buttons = b.removeFromBottom (26);
        openFolderButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2 + 10).reduced (1, 0));
        rescanButton.setBounds (buttons.reduced (1, 0));
        b.removeFromBottom (4);
        changeFolderButton.setBounds (b.removeFromBottom (26).reduced (1, 0));
        b.removeFromBottom (6);
        bankList.setBounds (b);

        auto l = listPanel.reduced (8, 6);
        l.removeFromTop (22);
        detailBounds = l.removeFromBottom (80).reduced (6, 4);
        table.setBounds (l);
        confirmBar.setBounds (detailBounds.expanded (6, 4));  // 詳しい情報の場所に重ねる（一覧の行は隠さない）
        auto cb = confirmBar.getLocalBounds().reduced (10, 8).removeFromBottom (26);
        confirmSave.setBounds (cb.removeFromLeft (150));
        cb.removeFromLeft (6);
        confirmDiscard.setBounds (cb.removeFromLeft (150));
        cb.removeFromLeft (6);
        confirmCancel.setBounds (cb.removeFromLeft (100));

        organizer.setBounds (getLocalBounds());

        auto f = filterPanel.reduced (10, 6);
        f.removeFromTop (22);
        searchBox.setBounds (f.removeFromTop (26));
        f.removeFromTop (6);
        auto label = [&] (const juce::String& s) { sectionLabels.push_back ({ f.removeFromTop (18), s }); };
        label (Lang::tr ("Category（どれかに当てはまる）", "Category (any of)"));
        layoutGrid (categoryButtons, f.removeFromTop (gridHeight (categoryButtons.size())), f.getWidth());
        f.removeFromTop (6);
        clearButton.setBounds (f.removeFromBottom (24).removeFromRight (120));
        f.removeFromBottom (6);
        label (Lang::tr ("Tags（すべて含む）", "Tags (all of)"));
        tagViewport.setBounds (f);
        const int w = f.getWidth() - tagViewport.getScrollBarThickness();
        tagHolder.setSize (w, gridHeight (tagButtons.size()));
        layoutGrid (tagButtons, tagHolder.getLocalBounds(), w);
    }

private:
    struct BankModel final : public juce::ListBoxModel
    {
        explicit BankModel (LibraryView& v) : view (v) {}
        int getNumRows() override { return view.contents.banks.size() + 2; }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
        {
            using namespace UIColours;
            if (selected)
                g.fillAll (panelEdge);
            g.setColour (selected ? text : textDim);
            g.setFont (uiFont (13.0f));
            const auto [all, bank] = view.bankForRow (row);
            int count = 0;
            for (const auto& e : view.contents.entries)
                if (all || e.bank == bank)
                    ++count;
            const auto name = all ? juce::String ("All") : (bank.isEmpty() ? juce::String ("Unsorted") : bank);
            g.drawText (name, 8, 0, w - 48, h, juce::Justification::centredLeft);
            g.drawText (juce::String (count), w - 44, 0, 38, h, juce::Justification::centredRight);
        }
        void selectedRowsChanged (int row) override
        {
            if (view.ignoreSelection || row < 0)
                return;
            const auto [all, bank] = view.bankForRow (row);
            view.filter.allBanks = all;
            view.filter.bank = bank;
            view.applyFilter();
        }
        LibraryView& view;
    };

    struct TableModel final : public juce::TableListBoxModel
    {
        explicit TableModel (LibraryView& v) : view (v) {}
        int getNumRows() override { return (int) view.shown.size(); }
        void paintRowBackground (juce::Graphics& g, int, int, int, bool selected) override
        {
            if (selected)
                g.fillAll (UIColours::panelEdge);
        }
        void paintCell (juce::Graphics& g, int row, int column, int w, int h, bool selected) override
        {
            if (! juce::isPositiveAndBelow (row, (int) view.shown.size()))
                return;
            const auto& e = *view.shown[(size_t) row];
            const bool current = view.getCurrentFile && e.file == view.getCurrentFile();
            using namespace UIColours;
            g.setColour (selected || current ? text : textDim);
            g.setFont (uiFont (13.0f, current && column == 1 ? juce::Font::bold : juce::Font::plain));
            juce::String s;
            switch ((VoiceLibrary::SortColumn) column)
            {
                case VoiceLibrary::SortColumn::name:     s = (current ? juce::String::fromUTF8 ("\xe2\x96\xb6 ") : juce::String ("   ")) + e.info.name; break;
                case VoiceLibrary::SortColumn::category: s = e.info.category; break;
                case VoiceLibrary::SortColumn::tags:     s = e.info.tags.joinIntoString (", "); break;
                case VoiceLibrary::SortColumn::bank:     s = e.bank.isEmpty() ? juce::String ("Unsorted") : e.bank; break;
                case VoiceLibrary::SortColumn::modified: s = e.modified.formatted ("%Y-%m-%d"); break;
            }
            g.drawText (s, 6, 0, w - 8, h, juce::Justification::centredLeft, true);
        }
        void sortOrderChanged (int column, bool forwards) override
        {
            view.sortColumn = (VoiceLibrary::SortColumn) column;
            view.sortForwards = forwards;
            view.applyFilter();
        }
        void selectedRowsChanged (int row) override
        {
            view.repaint (view.detailBounds);
            if (view.ignoreSelection || ! juce::isPositiveAndBelow (row, (int) view.shown.size()))
                return;
            if (view.onChoose)
                view.onChoose (view.shown[(size_t) row]->file);
        }
        LibraryView& view;
    };

    BankModel bankModel;
    TableModel tableModel;
    juce::ListBox bankList;
    juce::TableListBox table;
    juce::TextEditor searchBox;
    std::vector<std::unique_ptr<juce::TextButton>> categoryButtons, tagButtons;
    juce::Component tagHolder;
    juce::Viewport tagViewport;
    juce::TextButton clearButton { "Clear Filter" }, openFolderButton { "Open Folder" }, rescanButton { "Rescan" },
        changeFolderButton { "Change Folder" }, organizeButton { "Organize" };
    std::unique_ptr<juce::FileChooser> folderChooser;
    LibraryOrganizer organizer;
    juce::TextButton confirmSave, confirmDiscard, confirmCancel;  // 文言は applyLanguage
    juce::String confirmName;
    // 編集中の音色を捨てるかの確認（一覧の下、詳しい情報の場所に重ねる）
    struct ConfirmBar final : public juce::Component
    {
        juce::String text;
        void paint (juce::Graphics& g) override
        {
            using namespace UIColours;
            g.setColour (panel);
            g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
            g.setColour (accent);
            g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
            g.setColour (UIColours::text);
            g.setFont (sentenceFont (13.0f));
            g.drawText (text, getLocalBounds().reduced (12, 0).removeFromTop (28), juce::Justification::centredLeft);
        }
    };
    ConfirmBar confirmBar;

    VoiceLibrary::Contents contents;
    VoiceLibrary::Filter filter;
    std::vector<const VoiceLibrary::Entry*> shown;
    VoiceLibrary::SortColumn sortColumn = VoiceLibrary::SortColumn::name;
    bool sortForwards = true, ignoreSelection = false;

    juce::Rectangle<int> bankPanel, listPanel, filterPanel, detailBounds;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> sectionLabels;

    static constexpr int kGridCols = 3, kGridRowH = 26;
    static int gridHeight (size_t n) { return (int) ((n + kGridCols - 1) / kGridCols) * kGridRowH; }
    static void layoutGrid (std::vector<std::unique_ptr<juce::TextButton>>& buttons, juce::Rectangle<int> area, int width)
    {
        const int w = (width - (kGridCols - 1) * 4) / kGridCols;
        for (size_t i = 0; i < buttons.size(); ++i)
            buttons[i]->setBounds (area.getX() + (int) (i % kGridCols) * (w + 4), area.getY() + (int) (i / kGridCols) * kGridRowH, w, kGridRowH - 4);
    }

    // 行 0 = すべて、1 = 未分類、2〜 = フォルダー
    std::pair<bool, juce::String> bankForRow (int row) const
    {
        if (row <= 0)
            return { true, {} };
        if (row == 1)
            return { false, {} };
        return { false, contents.banks[row - 2] };
    }

    std::unique_ptr<juce::TextButton> makeToggle (const juce::String& name, std::function<void()> onClick, juce::Component* parent = nullptr)
    {
        auto b = std::make_unique<juce::TextButton> (name);
        b->setClickingTogglesState (true);
        b->setWantsKeyboardFocus (false);
        b->setColour (juce::TextButton::buttonColourId, UIColours::background);
        b->setColour (juce::TextButton::buttonOnColourId, UIColours::accent);
        b->setColour (juce::TextButton::textColourOffId, UIColours::text);
        b->setColour (juce::TextButton::textColourOnId, juce::Colours::white);
        b->onClick = std::move (onClick);
        (parent != nullptr ? *parent : static_cast<juce::Component&> (*this)).addAndMakeVisible (*b);
        return b;
    }

    // タグの候補 ＋ ファイルに付いているタグ
    void rebuildTagButtons()
    {
        auto names = VoiceFile::tagCandidates();
        juce::StringArray extra;
        for (const auto& e : contents.entries)
            for (const auto& t : e.info.tags)
                if (! names.contains (t))
                    extra.addIfNotAlreadyThere (t);
        extra.sortNatural();
        names.addArray (extra);
        if (tagButtons.size() == (size_t) names.size())
        {
            bool same = true;
            for (int i = 0; i < names.size() && same; ++i)
                same = tagButtons[(size_t) i]->getButtonText() == names[i];
            if (same)
                return;
        }
        tagButtons.clear();
        for (const auto& t : names)
        {
            auto b = makeToggle (t, [this] { updateFilterFromButtons(); }, &tagHolder);
            b->setToggleState (filter.tags.contains (t), juce::dontSendNotification);
            tagButtons.push_back (std::move (b));
        }
        for (int i = filter.tags.size(); --i >= 0;)
            if (! names.contains (filter.tags[i]))
                filter.tags.remove (i);
        resized();
    }

    void updateFilterFromButtons()
    {
        filter.categories.clear();
        for (const auto& b : categoryButtons)
            if (b->getToggleState())
                filter.categories.add (b->getButtonText());
        filter.tags.clear();
        for (const auto& b : tagButtons)
            if (b->getToggleState())
                filter.tags.add (b->getButtonText());
        applyFilter();
    }

    void clearFilter()
    {
        for (auto* list : { &categoryButtons, &tagButtons })
            for (auto& b : *list)
                b->setToggleState (false, juce::dontSendNotification);
        searchBox.setText ({}, juce::dontSendNotification);
        filter.text.clear();
        updateFilterFromButtons();
    }

    void applyFilter()
    {
        shown.clear();
        for (const auto& e : contents.entries)
            if (filter.matches (e))
                shown.push_back (&e);
        VoiceLibrary::sort (shown, sortColumn, sortForwards);
        {
            const juce::ScopedValueSetter<bool> svs (ignoreSelection, true);
            const int bankRow = filter.allBanks ? 0 : (filter.bank.isEmpty() ? 1 : contents.banks.indexOf (filter.bank) + 2);
            bankList.selectRow (bankRow, true, true);
            table.updateContent();
        }
        selectCurrent();
        repaint();
    }

    const VoiceLibrary::Entry* selectedEntry() const
    {
        const int row = table.getSelectedRow();
        return juce::isPositiveAndBelow (row, (int) shown.size()) ? shown[(size_t) row] : nullptr;
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryView)
};
