#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UIColours.h"
#include "UIFont.h"
#include "VoiceLibrary.h"
#include "Lang.h"

// 整理画面（Library ページの「Organize」で切り替える。AD-6 の LibraryOrganizer.h と同じ形）。
//   左右 2 列: バンクを選んで音色を移動・コピー。バンクの作成・名前変更・削除（空のときだけ）
//   右: 選んだ音色にカテゴリー・タグをまとめて設定、ごみ箱へ削除。タグ候補の追加・名前変更（既にある名前なら統合）・削除・並べ替え
class LibraryOrganizer final : public juce::Component
{
public:
    std::function<juce::File()> getCurrentFile;
    // 今の音色のファイルが動いた・消えた（file が空）・情報欄が書き換わった（info が null でない）
    std::function<void (const juce::File& file, const VoiceFile::Info* info)> onCurrentChanged;
    std::function<void (const juce::File&)> onLoad;  // ダブルクリックで読み込む
    std::function<void()> onClose;

    static void styleButton (juce::TextButton& b)
    {
        b.setColour (juce::TextButton::buttonColourId, UIColours::background);
        b.setWantsKeyboardFocus (false);
    }
    static void styleEditor (juce::TextEditor& e)
    {
        e.setColour (juce::TextEditor::backgroundColourId, juce::Colours::white);
        e.setColour (juce::TextEditor::textColourId, UIColours::text);
        e.setColour (juce::TextEditor::outlineColourId, UIColours::panelEdge);
        e.setFont (uiFont (13.0f));
    }

    //==========================================================================
    // 確認・名前の入力（整理画面に重ねる）。ボタンは最大 3 つ、空文字のボタンは出さない。最後のボタン = やめる
    struct Prompt final : public juce::Component
    {
        Prompt()
        {
            styleEditor (input);
            input.onReturnKey = [this] { press (0); };
            input.onEscapeKey = [this] { press (lastButton()); };
            addChildComponent (input);
            for (int i = 0; i < 3; ++i)
            {
                auto& b = buttons[(size_t) i];
                styleButton (b);
                b.onClick = [this, i] { press (i); };
                addChildComponent (b);
            }
        }

        void open (const juce::String& message, const std::array<juce::String, 3>& names, std::function<void (int, const juce::String&)> cb,
                   bool showInput = false, const juce::String& initial = {})
        {
            text = message;
            callback = std::move (cb);
            for (int i = 0; i < 3; ++i)
            {
                buttons[(size_t) i].setButtonText (names[(size_t) i]);
                buttons[(size_t) i].setVisible (names[(size_t) i].isNotEmpty());
            }
            input.setVisible (showInput);
            input.setText (initial, juce::dontSendNotification);
            setVisible (true);
            toFront (false);
            resized();
            repaint();
            if (showInput && isShowing())
            {
                input.grabKeyboardFocus();
                input.selectAll();
            }
        }

        // テストからも押す
        void press (int index, const juce::String& typed = {})
        {
            if (! isVisible())
                return;
            if (typed.isNotEmpty())
                input.setText (typed, juce::dontSendNotification);
            setVisible (false);
            if (auto cb = std::exchange (callback, nullptr))
                cb (index, input.getText().trim());
        }
        void cancel() { press (lastButton()); }
        const juce::String& getText() const { return text; }

        void paint (juce::Graphics& g) override
        {
            using namespace UIColours;
            g.fillAll (juce::Colours::black.withAlpha (0.35f));
            const auto box = boxBounds().toFloat();
            g.setColour (panel);
            g.fillRoundedRectangle (box, 8.0f);
            g.setColour (panelEdge);
            g.drawRoundedRectangle (box.reduced (0.5f), 8.0f, 1.0f);
            g.setColour (UIColours::text);
            g.setFont (sentenceFont (13.0f));
            g.drawFittedText (text, boxBounds().reduced (16, 0).removeFromTop (56).withTrimmedTop (10), juce::Justification::topLeft, 3, 1.0f);
        }

        void resized() override
        {
            auto r = boxBounds().reduced (16, 0);
            r.removeFromTop (56);
            if (input.isVisible())
            {
                input.setBounds (r.removeFromTop (26));
                r.removeFromTop (10);
            }
            auto row = r.removeFromTop (28);
            for (int i = 2; i >= 0; --i)
                if (buttons[(size_t) i].isVisible())
                {
                    buttons[(size_t) i].setBounds (row.removeFromRight (i == lastButton() ? 100 : 130));
                    row.removeFromRight (8);
                }
        }

        void mouseDown (const juce::MouseEvent&) override {}  // 後ろの操作を止める

    private:
        juce::String text;
        juce::TextEditor input;
        std::array<juce::TextButton, 3> buttons;
        std::function<void (int, const juce::String&)> callback;

        int lastButton() const
        {
            for (int i = 2; i >= 0; --i)
                if (buttons[(size_t) i].getButtonText().isNotEmpty() && buttons[(size_t) i].isVisible())
                    return i;
            return 0;
        }
        juce::Rectangle<int> boxBounds() const
        {
            return getLocalBounds().withSizeKeepingCentre (juce::jmin (480, getWidth() - 32), input.isVisible() ? 146 : 110);
        }
    };

    //==========================================================================
    // 1 列: バンクを選び、その中の音色を並べる（下の階層も含む）。複数選べる
    struct Column final : public juce::Component, private juce::ListBoxModel
    {
        explicit Column (LibraryOrganizer& o) : owner (o)
        {
            bankBox.onChange = [this]
            {
                bank = bankBox.getSelectedId() <= 1 ? juce::String() : owner.contents.banks[bankBox.getSelectedId() - 2];
                refresh();
                owner.setActive (*this);
            };
            addAndMakeVisible (bankBox);
            list.setModel (this);
            list.setMultipleSelectionEnabled (true);
            list.setRowHeight (22);
            list.setColour (juce::ListBox::backgroundColourId, juce::Colours::white);
            list.setWantsKeyboardFocus (false);
            addAndMakeVisible (list);
            for (auto* b : { &newBank, &renameBank, &deleteBank })
            {
                styleButton (*b);
                addAndMakeVisible (*b);
            }
            newBank.onClick = [this] { owner.askNewBank (*this); };
            renameBank.onClick = [this] { owner.askRenameBank (*this); };
            deleteBank.onClick = [this] { owner.askDeleteBank (*this); };
        }
        ~Column() override { list.setModel (nullptr); }

        void applyLanguage()
        {
            newBank.setTooltip (Lang::tr ("新しいバンク（フォルダー）を作る", "Create a new bank (folder)"));
            renameBank.setTooltip (Lang::tr ("このバンクの名前を変える", "Rename this bank"));
            deleteBank.setTooltip (Lang::tr ("このバンクを削除する（空のときだけ）", "Delete this bank (only when empty)"));
        }

        juce::String bank;  // 空文字 = 未分類
        std::vector<const VoiceLibrary::Entry*> shown;

        void setBank (const juce::String& b)
        {
            bank = b;
            fillBanks();
            refresh();
        }

        void fillBanks()
        {
            const auto& banks = owner.contents.banks;
            bankBox.clear (juce::dontSendNotification);
            bankBox.addItem ("Unsorted", 1);
            for (int i = 0; i < banks.size(); ++i)
                bankBox.addItem (banks[i], i + 2);
            const int idx = banks.indexOf (bank);
            if (idx < 0)
                bank = {};
            bankBox.setSelectedId (idx >= 0 ? idx + 2 : 1, juce::dontSendNotification);
            renameBank.setEnabled (bank.isNotEmpty());
            deleteBank.setEnabled (bank.isNotEmpty());
        }

        void refresh (const juce::Array<juce::File>& select = {})
        {
            shown.clear();
            for (const auto& e : owner.contents.entries)
                if (e.bank == bank)
                    shown.push_back (&e);
            VoiceLibrary::sort (shown, VoiceLibrary::SortColumn::name, true);
            list.updateContent();
            list.deselectAllRows();
            for (size_t i = 0; i < shown.size(); ++i)
                if (select.contains (shown[i]->file))
                    list.selectRow ((int) i, true, false);
            renameBank.setEnabled (bank.isNotEmpty());
            deleteBank.setEnabled (bank.isNotEmpty());
            list.repaint();
            owner.updateButtons();
        }

        juce::Array<juce::File> selectedFiles() const
        {
            juce::Array<juce::File> files;
            for (int i = 0; i < list.getNumSelectedRows(); ++i)
                if (const int row = list.getSelectedRow (i); juce::isPositiveAndBelow (row, (int) shown.size()))
                    files.add (shown[(size_t) row]->file);
            return files;
        }

        // テスト用: 名前で選ぶ
        void selectByName (const juce::StringArray& names)
        {
            list.deselectAllRows();
            for (size_t i = 0; i < shown.size(); ++i)
                if (names.contains (shown[i]->info.name))
                    list.selectRow ((int) i, true, false);
            owner.setActive (*this);
        }

        juce::StringArray names() const
        {
            juce::StringArray n;
            for (auto* e : shown)
                n.add (e->info.name);
            return n;
        }

        void resized() override
        {
            auto r = getLocalBounds();
            auto top = r.removeFromTop (26);
            deleteBank.setBounds (top.removeFromRight (56));
            top.removeFromRight (4);
            renameBank.setBounds (top.removeFromRight (64));
            top.removeFromRight (4);
            newBank.setBounds (top.removeFromRight (48));
            top.removeFromRight (6);
            bankBox.setBounds (top);
            r.removeFromTop (6);
            list.setBounds (r);
        }

    private:
        LibraryOrganizer& owner;
        juce::ComboBox bankBox;
        juce::ListBox list;
        juce::TextButton newBank { "New" }, renameBank { "Rename" }, deleteBank { "Delete" };

        int getNumRows() override { return (int) shown.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
        {
            if (! juce::isPositiveAndBelow (row, (int) shown.size()))
                return;
            using namespace UIColours;
            if (selected)
                g.fillAll (panelEdge);
            const auto& e = *shown[(size_t) row];
            const bool current = owner.getCurrentFile && e.file == owner.getCurrentFile();
            g.setColour (selected || current ? text : textDim);
            g.setFont (uiFont (13.0f, current ? juce::Font::bold : juce::Font::plain));
            const int nameW = juce::jmin (170, w / 2);
            g.drawText ((current ? juce::String::fromUTF8 ("\xe2\x96\xb6 ") : juce::String ("   ")) + e.info.name, 4, 0, nameW, h, juce::Justification::centredLeft, true);
            g.setFont (uiFont (11.0f));
            g.setColour (textDim);
            g.drawText (e.info.category + (e.info.tags.isEmpty() ? juce::String() : "  " + e.info.tags.joinIntoString (", ")),
                        nameW + 8, 0, w - nameW - 12, h, juce::Justification::centredLeft, true);
        }
        void listBoxItemClicked (int, const juce::MouseEvent&) override { owner.setActive (*this); }
        void backgroundClicked (const juce::MouseEvent&) override { list.deselectAllRows(); owner.setActive (*this); }
        void selectedRowsChanged (int) override { owner.updateButtons(); }
        void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override
        {
            if (juce::isPositiveAndBelow (row, (int) shown.size()) && owner.onLoad)
                owner.onLoad (shown[(size_t) row]->file);
            owner.repaint();
        }
    };

    //==========================================================================
    LibraryOrganizer() : left (*this), right (*this), tagModel (*this)
    {
        setOpaque (true);
        addAndMakeVisible (left);
        addAndMakeVisible (right);

        for (auto* b : { &copyRight, &moveRight, &copyLeft, &moveLeft, &closeButton, &setCategoryButton, &addTagButton,
                         &removeTagButton, &deleteVoicesButton, &tagAddButton, &tagRenameButton, &tagDeleteButton, &tagUpButton, &tagDownButton })
        {
            styleButton (*b);
            addAndMakeVisible (*b);
        }
        copyRight.onClick = [this] { transferSelection (left, false); };
        moveRight.onClick = [this] { transferSelection (left, true); };
        copyLeft.onClick = [this] { transferSelection (right, false); };
        moveLeft.onClick = [this] { transferSelection (right, true); };
        closeButton.onClick = [this] { if (onClose) onClose(); };

        categoryBox.addItem ("(none)", 1);
        categoryBox.addItemList (VoiceFile::categories(), 2);
        categoryBox.setSelectedId (1, juce::dontSendNotification);
        addAndMakeVisible (categoryBox);
        addAndMakeVisible (tagBox);
        setCategoryButton.onClick = [this]
        {
            const int id = categoryBox.getSelectedId();
            setCategoryForSelection (id <= 1 ? juce::String() : VoiceFile::categories()[id - 2]);
        };
        addTagButton.onClick = [this] { if (tagBox.getText().isNotEmpty()) addTagToSelection (tagBox.getText()); };
        removeTagButton.onClick = [this] { if (tagBox.getText().isNotEmpty()) removeTagFromSelection (tagBox.getText()); };
        deleteVoicesButton.onClick = [this] { askDeleteSelection(); };

        tagList.setModel (&tagModel);
        tagList.setRowHeight (22);
        tagList.setColour (juce::ListBox::backgroundColourId, juce::Colours::white);
        tagList.setWantsKeyboardFocus (false);
        addAndMakeVisible (tagList);
        styleEditor (tagInput);
        tagInput.onReturnKey = [this] { unfocusAllComponents(); };
        tagInput.onEscapeKey = [this] { unfocusAllComponents(); };
        addAndMakeVisible (tagInput);
        tagAddButton.onClick = [this] { addTagCandidate (tagInput.getText().isNotEmpty() ? tagInput.getText() : selectedTag()); };
        tagRenameButton.onClick = [this] { askRenameTag (selectedTag(), tagInput.getText()); };
        tagDeleteButton.onClick = [this] { askDeleteTag (selectedTag()); };
        tagUpButton.onClick = [this] { moveTagCandidate (selectedTag(), -1); };
        tagDownButton.onClick = [this] { moveTagCandidate (selectedTag(), 1); };

        addChildComponent (prompt);
    }

    ~LibraryOrganizer() override { tagList.setModel (nullptr); }

    void rescan()
    {
        const auto keepL = left.selectedFiles(), keepR = right.selectedFiles();
        rescanAndSelect (keepL, keepR);
    }

    void visibilityChanged() override
    {
        if (isVisible())
        {
            if (! initialised)  // 最初は右の列を 2 つ目のバンクに
            {
                initialised = true;
                contents = VoiceLibrary::scan (VoiceFile::defaultFolder());
                left.bank = contents.banks[0];
                right.bank = contents.banks.size() > 1 ? contents.banks[1] : contents.banks[0];
            }
            rescan();
        }
        else
            prompt.setVisible (false);
    }

    // テスト用
    Column& getLeft() { return left; }
    Column& getRight() { return right; }
    Prompt& getPrompt() { return prompt; }
    const VoiceLibrary::Contents& getContents() const { return contents; }
    const juce::StringArray& getCandidates() const { return candidates; }

    //==========================================================================
    // 移動・コピー（from の列で選んだ音色を、もう一方の列のバンクへ）
    void transferSelection (Column& from, bool move)
    {
        auto* to = (&from == &left) ? &right : &left;
        const auto files = from.selectedFiles();
        if (files.isEmpty() || left.bank == right.bank)  // 同じバンクの間では送らない
            return;
        const auto destDir = VoiceLibrary::bankFolder (to->bank);
        int collisions = 0;
        for (const auto& f : files)
            if (VoiceLibrary::wouldCollide (f, destDir))
                ++collisions;
        auto run = [this, files, destDir, move, to] (bool number)
        {
            const auto current = currentFile();
            juce::Array<juce::File> done;
            int failed = 0;
            for (const auto& f : files)
            {
                const bool overwritesCurrent = ! number && current != juce::File() && f != current && VoiceLibrary::targetFor (f, destDir) == current;
                const auto r = VoiceLibrary::transfer (f, destDir, move, number);
                if (! r.ok)
                {
                    ++failed;
                    continue;
                }
                done.add (r.to);
                if (overwritesCurrent)
                    notifyCurrent ({}, nullptr);  // 今の音色のファイルは別の音色になった
                else if (move && f == current)
                    notifyCurrent (r.to, &r.info);
            }
            rescanAndSelect (to == &left ? done : left.selectedFiles(), to == &right ? done : right.selectedFiles());
            if (failed > 0)
                showMessage (juce::String (failed) + (move ? Lang::tr (" 音色を移動できませんでした", " voice(s) could not be moved")
                                                         : Lang::tr (" 音色をコピーできませんでした", " voice(s) could not be copied")));
        };
        if (collisions == 0)
        {
            run (true);
            return;
        }
        prompt.open (Lang::tr ("移す先のバンクに、同じ名前の音色があります: ", "Voices with the same name already in the destination bank: ") + juce::String (collisions),
                     { Lang::tr ("番号を付ける", "Add Number"), Lang::tr ("上書き", "Overwrite"), cancelText() },
                     [run] (int i, const juce::String&)
                     {
                         if (i == 0)
                             run (true);
                         else if (i == 1)
                             run (false);
                     });
    }

    //==========================================================================
    // 選んだ音色（最後に触った列）へのまとめての操作
    void setCategoryForSelection (const juce::String& category)
    {
        applyToSelection ([category] (VoiceFile::Info& i) { i.category = category; });
    }
    void addTagToSelection (const juce::String& tagIn)
    {
        const auto tag = VoiceFile::tagKey (tagIn);
        applyToSelection ([tag] (VoiceFile::Info& i) { i.tags.addIfNotAlreadyThere (tag); });
    }
    void removeTagFromSelection (const juce::String& tagIn)
    {
        const auto tag = VoiceFile::tagKey (tagIn);
        applyToSelection ([tag] (VoiceFile::Info& i) { i.tags.removeString (tag); });
    }

    // 文言を今の言語に入れ直す（LibraryView から）
    void applyLanguage()
    {
        using Lang::tr;
        left.applyLanguage();
        right.applyLanguage();
        tagInput.setTextToShowWhenEmpty (tr ("タグの名前", "Tag name"), UIColours::textDim);
        tagAddButton.setTooltip (tr ("打ち込んだタグを一覧に加える（空なら、選んだ「一覧にない」タグを加える）",
                                     "Add the typed tag to the list (if empty, the selected tag that is not in the list)"));
        tagRenameButton.setTooltip (tr ("選んだタグを、打ち込んだ名前に変える。同じ名前があればまとめる。音色ファイルも書き換える",
                                        "Rename the selected tag to the typed name, merging if it exists. Voice files are rewritten too"));
        tagDeleteButton.setTooltip (tr ("選んだタグを、一覧と音色ファイルから外す", "Remove the selected tag from the list and from voice files"));
        repaint();
    }

    void askDeleteSelection()
    {
        const auto files = active->selectedFiles();
        if (files.isEmpty())
            return;
        prompt.open (Lang::tr ("選んだ音色をごみ箱に入れます: ", "Move the selected voices to the Recycle Bin: ") + juce::String (files.size()),
                     { deleteText(), {}, cancelText() },
                     [this, files] (int i, const juce::String&)
                     {
                         if (i != 0)
                             return;
                         const auto current = currentFile();
                         int failed = 0;
                         for (const auto& f : files)
                         {
                             if (! VoiceLibrary::trashFunction() (f))
                                 ++failed;
                             else if (f == current)
                                 notifyCurrent ({}, nullptr);
                         }
                         rescan();
                         if (failed > 0)
                             showMessage (juce::String (failed) + Lang::tr (" 音色を削除できませんでした", " voice(s) could not be deleted"));
                     });
    }

    //==========================================================================
    // バンク
    void askNewBank (Column& col)
    {
        prompt.open (Lang::tr ("新しいバンクの名前", "Name of the new bank"), { Lang::tr ("作る", "Create"), {}, cancelText() },
                     [this, &col] (int i, const juce::String& name) { if (i == 0) createBank (col, name); }, true);
    }

    bool createBank (Column& col, const juce::String& nameIn)
    {
        const auto name = nameIn.trim();
        if (! VoiceLibrary::isLegalBankName (name))
            return showMessage (Lang::tr ("バンクの名前に使えない文字があります: ", "The bank name contains characters that cannot be used: ") + name);
        const auto dir = VoiceLibrary::bankFolder (name);
        if (dir.exists())
            return showMessage (Lang::tr ("同じ名前のバンクがあります: ", "A bank with this name already exists: ") + name);
        if (! dir.createDirectory())
            return showMessage (Lang::tr ("バンクを作れませんでした: ", "Could not create the bank: ") + dir.getFullPathName());
        col.bank = name;
        rescan();
        return true;
    }

    void askRenameBank (Column& col)
    {
        if (col.bank.isEmpty())
            return;
        prompt.open (Lang::tr ("バンクの新しい名前: ", "New name for the bank: ") + col.bank, { renameText(), {}, cancelText() },
                     [this, &col] (int i, const juce::String& name) { if (i == 0) renameBank (col, name); }, true, col.bank);
    }

    bool renameBank (Column& col, const juce::String& nameIn)
    {
        const auto name = nameIn.trim();
        const auto oldName = col.bank;
        if (oldName.isEmpty() || name == oldName)
            return false;
        if (! VoiceLibrary::isLegalBankName (name))
            return showMessage (Lang::tr ("バンクの名前に使えない文字があります: ", "The bank name contains characters that cannot be used: ") + name);
        const auto oldDir = VoiceLibrary::bankFolder (oldName), newDir = VoiceLibrary::bankFolder (name);
        if (newDir.exists())  // 大文字小文字だけの変更も、いったん別の名前を経由してもらう
            return showMessage (Lang::tr ("同じ名前のバンクがあります: ", "A bank with this name already exists: ") + name);
        const auto current = currentFile();
        const bool currentInside = current.isAChildOf (oldDir);
        const auto rel = current.getRelativePathFrom (oldDir);
        if (! oldDir.moveFileTo (newDir))
            return showMessage (Lang::tr ("バンクの名前を変えられませんでした（中のファイルをほかのアプリが開いていないか確かめてください）",
                                          "Could not rename the bank (check that no app has its files open)"));
        for (auto* c : { &left, &right })
            if (c->bank == oldName)
                c->bank = name;
        if (currentInside)
            notifyCurrent (newDir.getChildFile (rel), nullptr);
        rescanAndSelect ({}, {});
        return true;
    }

    void askDeleteBank (Column& col)
    {
        if (col.bank.isEmpty())
            return;
        if (! VoiceLibrary::isBankEmpty (col.bank))
        {
            showMessage (Lang::tr ("削除できるのは空のバンクだけです。先に中の音色を移すか削除してください", "Only empty banks can be deleted. Move or delete its voices first"));
            return;
        }
        prompt.open (Lang::tr ("バンクを削除します: ", "Delete the bank: ") + col.bank, { deleteText(), {}, cancelText() },
                     [this, &col] (int i, const juce::String&) { if (i == 0) deleteBank (col); });
    }

    bool deleteBank (Column& col)
    {
        const auto bank = col.bank;
        if (! VoiceLibrary::isBankEmpty (bank) || ! VoiceLibrary::bankFolder (bank).deleteFile())
            return showMessage (Lang::tr ("バンクを削除できませんでした: ", "Could not delete the bank: ") + bank);
        for (auto* c : { &left, &right })
            if (c->bank == bank)
                c->bank = {};
        rescanAndSelect ({}, {});
        return true;
    }

    //==========================================================================
    // タグの候補
    void addTagCandidate (const juce::String& nameIn)
    {
        const auto name = VoiceFile::tagKey (nameIn);
        if (name.isEmpty())
            return;
        if (candidates.contains (name))
        {
            showMessage (Lang::tr ("すでにタグの一覧にあります: ", "Already in the tag list: ") + name);
            return;
        }
        candidates.add (name);
        saveCandidates();
        tagInput.clear();
        rescan();
        selectTag (name);
    }

    void askRenameTag (const juce::String& fromIn, const juce::String& toIn)
    {
        const auto from = VoiceFile::tagKey (fromIn);
        const auto to = VoiceFile::tagKey (toIn);
        if (from.isEmpty() || to.isEmpty() || to == from)
            return;
        const int n = countFilesWithTag (from);
        const bool merge = findTagRow (to) >= 0;
        if (! merge && n == 0)
        {
            renameTag (from, to);
            return;
        }
        const auto q = [] (const juce::String& s) { return "\"" + s + "\""; };
        const auto message = Lang::isJapanese()
            ? (merge ? q (to) + Lang::tr (" はすでにあります。", "") + q (from) + Lang::tr (" をこれにまとめます。", "")
                     : Lang::tr ("タグ ", "") + q (from) + Lang::tr (" を ", "") + q (to) + Lang::tr (" に変えます。", ""))
                  + Lang::tr ("書き換える音色ファイル: ", "") + juce::String (n)
            : (merge ? q (to) + " already exists. Merge " + q (from) + " into " + q (to) + ". "
                     : "Rename the tag " + q (from) + " to " + q (to) + ". ")
                  + juce::String (n) + " voice file(s) will be rewritten";
        prompt.open (message, { merge ? Lang::tr ("まとめる", "Merge") : renameText(), {}, cancelText() },
                     [this, from, to] (int i, const juce::String&) { if (i == 0) renameTag (from, to); });
    }

    void renameTag (const juce::String& from, const juce::String& to)
    {
        if (const int idx = candidates.indexOf (from); idx >= 0)
        {
            if (candidates.contains (to))
                candidates.remove (idx);
            else
                candidates.set (idx, to);
        }
        saveCandidates();
        rewriteFilesWithTag (from, [from, to] (VoiceFile::Info& i)
        {
            if (const int idx = i.tags.indexOf (from); idx >= 0)
            {
                if (i.tags.contains (to))
                    i.tags.remove (idx);
                else
                    i.tags.set (idx, to);
            }
        });
        tagInput.clear();
        rescan();
        selectTag (to);
    }

    void askDeleteTag (const juce::String& tagIn)
    {
        const auto tag = VoiceFile::tagKey (tagIn);
        if (tag.isEmpty())
            return;
        const int n = countFilesWithTag (tag);
        prompt.open (Lang::isJapanese() ? Lang::tr ("タグ \"", "") + tag + Lang::tr ("\" を一覧と音色ファイルから外します。書き換える音色ファイル: ", "") + juce::String (n)
                                        : "Remove the tag \"" + tag + "\" from the list and from " + juce::String (n) + " voice file(s)",
                     { deleteText(), {}, cancelText() },
                     [this, tag] (int i, const juce::String&) { if (i == 0) deleteTag (tag); });
    }

    void deleteTag (const juce::String& tag)
    {
        candidates.removeString (tag);
        saveCandidates();
        rewriteFilesWithTag (tag, [tag] (VoiceFile::Info& i) { i.tags.removeString (tag); });
        rescan();
    }

    void moveTagCandidate (const juce::String& tagIn, int delta)
    {
        const auto tag = VoiceFile::tagKey (tagIn);
        const int idx = candidates.indexOf (tag);
        if (idx < 0 || ! juce::isPositiveAndBelow (idx + delta, candidates.size()))
            return;
        candidates.move (idx, idx + delta);
        saveCandidates();
        rescan();
        selectTag (tag);
    }

    void selectTag (const juce::String& tag)
    {
        if (const int row = findTagRow (tag); row >= 0)
            tagList.selectRow (row);
        else
            tagList.deselectAllRows();
    }

    juce::String selectedTag() const
    {
        const int row = tagList.getSelectedRow();
        return juce::isPositiveAndBelow (row, (int) tagRows.size()) ? tagRows[(size_t) row].name : juce::String();
    }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        g.fillAll (col::bg);
        for (auto* c : { &left, &right })
        {
            const auto r = c->getBounds().expanded (6).toFloat();
            g.setColour (panel);
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (c == active ? accent : panelEdge);
            g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        }
        g.setColour (panel);
        g.fillRoundedRectangle (sidePanel.toFloat(), 8.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (sidePanel.toFloat().reduced (0.5f), 8.0f, 1.0f);
        if (left.bank == right.bank)
        {
            g.setColour (accent);
            g.setFont (uiFont (12.0f));
            g.drawFittedText (Lang::tr ("同じバンクです。\n別のバンクを\n選んでください", "Same bank.\nChoose a different\ndestination bank"), sameBankNote, juce::Justification::centred, 3, 1.0f);
        }

        g.setColour (textDim);
        g.setFont (uiFont (12.0f, juce::Font::bold));
        g.drawText ("SELECTED", selectedTitle, juce::Justification::centredLeft);
        g.drawText ("TAGS", tagsTitle, juce::Justification::centredLeft);
        g.setFont (uiFont (11.0f));
        const int n = active->selectedFiles().size();
        g.drawText (juce::String (n) + (active == &left ? Lang::tr (" 音色（左の列）", " in left column") : Lang::tr (" 音色（右の列）", " in right column")), selectedTitle, juce::Justification::centredRight);
        g.drawText (juce::String (candidates.size()) + Lang::tr (" 個", " in list"), tagsTitle, juce::Justification::centredRight);
        g.setFont (uiFont (12.0f));
        for (const auto& [r, s] : labels)
            g.drawText (s, r, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds();
        sidePanel = r.removeFromRight (320);
        r.removeFromRight (8);
        const int colW = (r.getWidth() - 120) / 2;
        left.setBounds (r.removeFromLeft (colW).reduced (6));
        right.setBounds (r.removeFromRight (colW).reduced (6));
        // 中央のボタン
        auto mid = r.reduced (8, 0);
        closeButton.setBounds (mid.removeFromBottom (28));
        auto stack = mid.withSizeKeepingCentre (mid.getWidth(), 28 * 4 + 6 * 2 + 24);
        sameBankNote = mid.withBottom (stack.getY() - 8).removeFromBottom (54);
        copyRight.setBounds (stack.removeFromTop (28));
        stack.removeFromTop (6);
        moveRight.setBounds (stack.removeFromTop (28));
        stack.removeFromTop (24);
        copyLeft.setBounds (stack.removeFromTop (28));
        stack.removeFromTop (6);
        moveLeft.setBounds (stack.removeFromTop (28));

        labels.clear();
        auto s = sidePanel.reduced (10, 6);
        selectedTitle = s.removeFromTop (22);
        auto row = [&] (const juce::String& label)
        {
            auto rr = s.removeFromTop (26);
            labels.push_back ({ rr.removeFromLeft (64), label });
            s.removeFromTop (4);
            return rr;
        };
        auto cat = row ("Category");
        setCategoryButton.setBounds (cat.removeFromRight (50));
        cat.removeFromRight (4);
        categoryBox.setBounds (cat);
        auto tag = row ("Tag");
        removeTagButton.setBounds (tag.removeFromRight (62));
        tag.removeFromRight (4);
        addTagButton.setBounds (tag.removeFromRight (44));
        tag.removeFromRight (4);
        tagBox.setBounds (tag);
        deleteVoicesButton.setBounds (s.removeFromTop (26).removeFromRight (140));
        s.removeFromTop (8);
        tagsTitle = s.removeFromTop (22);
        auto buttons = s.removeFromBottom (24);
        const int bw = (buttons.getWidth() - 4 * 4 - 2 * 32) / 3;
        for (auto* b : { &tagAddButton, &tagRenameButton, &tagDeleteButton })
        {
            b->setBounds (buttons.removeFromLeft (bw));
            buttons.removeFromLeft (4);
        }
        tagUpButton.setBounds (buttons.removeFromLeft (32));
        buttons.removeFromLeft (4);
        tagDownButton.setBounds (buttons.removeFromLeft (32));
        s.removeFromBottom (4);
        tagInput.setBounds (s.removeFromBottom (26));
        s.removeFromBottom (4);
        tagList.setBounds (s);

        prompt.setBounds (getLocalBounds());
    }

private:
    struct TagRow
    {
        juce::String name;
        bool candidate = true;
        int count = 0;
    };

    struct TagModel final : public juce::ListBoxModel
    {
        explicit TagModel (LibraryOrganizer& o) : owner (o) {}
        int getNumRows() override { return (int) owner.tagRows.size(); }
        void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
        {
            if (! juce::isPositiveAndBelow (row, (int) owner.tagRows.size()))
                return;
            using namespace UIColours;
            if (selected)
                g.fillAll (panelEdge);
            const auto& t = owner.tagRows[(size_t) row];
            g.setFont (uiFont (13.0f));
            g.setColour (t.candidate ? text : textDim);
            g.drawText (t.name + (t.candidate ? juce::String() : Lang::tr ("（一覧にない）", " (not in list)")), 6, 0, w - 50, h, juce::Justification::centredLeft, true);
            g.setColour (textDim);
            g.setFont (uiFont (11.0f));
            g.drawText (juce::String (t.count), w - 44, 0, 38, h, juce::Justification::centredRight);
        }
        void selectedRowsChanged (int row) override
        {
            if (juce::isPositiveAndBelow (row, (int) owner.tagRows.size()))
                owner.tagInput.setText (owner.tagRows[(size_t) row].name, juce::dontSendNotification);
            owner.updateButtons();
        }
        LibraryOrganizer& owner;
    };

    Column left, right;
    Column* active = &left;
    VoiceLibrary::Contents contents;
    juce::StringArray candidates;
    std::vector<TagRow> tagRows;
    bool initialised = false;

    juce::TextButton copyRight { juce::String::fromUTF8 ("Copy \xe2\x86\x92") }, moveRight { juce::String::fromUTF8 ("Move \xe2\x86\x92") },
        copyLeft { juce::String::fromUTF8 ("\xe2\x86\x90 Copy") }, moveLeft { juce::String::fromUTF8 ("\xe2\x86\x90 Move") },
        closeButton { "Back to List" };
    juce::ComboBox categoryBox, tagBox;
    juce::TextButton setCategoryButton { "Set" }, addTagButton { "Add" }, removeTagButton { "Remove" },
        deleteVoicesButton { "Delete (to Bin)" };
    TagModel tagModel;
    juce::ListBox tagList;
    juce::TextEditor tagInput;
    juce::TextButton tagAddButton { "Add" }, tagRenameButton { "Rename" }, tagDeleteButton { "Delete" },
        tagUpButton { juce::String::fromUTF8 ("\xe2\x86\x91") }, tagDownButton { juce::String::fromUTF8 ("\xe2\x86\x93") };
    Prompt prompt;

    juce::Rectangle<int> sidePanel, selectedTitle, tagsTitle, sameBankNote;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> labels;

    juce::File currentFile() const { return getCurrentFile ? getCurrentFile() : juce::File(); }

    void notifyCurrent (const juce::File& file, const VoiceFile::Info* info)
    {
        if (onCurrentChanged)
            onCurrentChanged (file, info);
    }

    void setActive (Column& c)
    {
        active = &c;
        updateButtons();
        repaint();
    }

    void updateButtons()
    {
        const bool any = active->selectedFiles().size() > 0;
        for (auto* b : { &setCategoryButton, &addTagButton, &removeTagButton, &deleteVoicesButton })
            b->setEnabled (any);
        const bool sameBank = left.bank == right.bank;
        copyRight.setEnabled (! sameBank && left.selectedFiles().size() > 0);
        moveRight.setEnabled (! sameBank && left.selectedFiles().size() > 0);
        copyLeft.setEnabled (! sameBank && right.selectedFiles().size() > 0);
        moveLeft.setEnabled (! sameBank && right.selectedFiles().size() > 0);
        repaint (sameBankNote);
        const auto tag = selectedTag();
        const int idx = candidates.indexOf (tag);
        tagRenameButton.setEnabled (tag.isNotEmpty());
        tagDeleteButton.setEnabled (tag.isNotEmpty());
        tagUpButton.setEnabled (idx > 0);
        tagDownButton.setEnabled (idx >= 0 && idx < candidates.size() - 1);
        repaint (selectedTitle);
    }

    // 確認のボタン
    static juce::String cancelText() { return Lang::tr ("キャンセル", "Cancel"); }
    static juce::String renameText() { return Lang::tr ("名前を変える", "Rename"); }
    static juce::String deleteText() { return Lang::tr ("削除", "Delete"); }

    bool showMessage (const juce::String& text)
    {
        prompt.open (text, { "OK", {}, {} }, nullptr);
        return false;
    }

    void rescanAndSelect (const juce::Array<juce::File>& selectLeft, const juce::Array<juce::File>& selectRight)
    {
        left.shown.clear();  // 古い一覧を指したままにしない
        right.shown.clear();
        contents = VoiceLibrary::scan (VoiceFile::defaultFolder());
        candidates = VoiceFile::tagCandidates();
        const auto keepTag = selectedTag();
        tagRows.clear();
        for (const auto& t : candidates)
            tagRows.push_back ({ t, true, 0 });
        juce::StringArray extra;
        for (const auto& e : contents.entries)
            for (const auto& t : e.info.tags)
                if (! candidates.contains (t))
                    extra.addIfNotAlreadyThere (t);
        extra.sortNatural();
        for (const auto& t : extra)
            tagRows.push_back ({ t, false, 0 });
        for (auto& row : tagRows)
            for (const auto& e : contents.entries)
                if (e.info.tags.contains (row.name))
                    ++row.count;
        tagList.updateContent();
        selectTag (keepTag);
        tagList.repaint();

        const auto keepBoxTag = VoiceFile::tagKey (tagBox.getText());
        tagBox.clear (juce::dontSendNotification);
        for (size_t i = 0; i < tagRows.size(); ++i)
            tagBox.addItem (tagRows[i].name, (int) i + 1);
        if (const int row = findTagRow (keepBoxTag); row >= 0)
            tagBox.setSelectedId (row + 1, juce::dontSendNotification);
        else if (! tagRows.empty())
            tagBox.setSelectedId (1, juce::dontSendNotification);

        left.fillBanks();
        right.fillBanks();
        left.refresh (selectLeft);
        right.refresh (selectRight);
        updateButtons();
        repaint();
    }

    void applyToSelection (const std::function<void (VoiceFile::Info&)>& change)
    {
        const auto files = active->selectedFiles();
        const auto current = currentFile();
        int failed = 0;
        for (const auto& f : files)
        {
            VoiceFile::Info info;
            if (! VoiceLibrary::rewriteInfo (f, change, &info))
                ++failed;
            else if (f == current)
                notifyCurrent (f, &info);
        }
        rescan();
        if (failed > 0)
            showMessage (juce::String (failed) + Lang::tr (" 個の音色ファイルを書き換えられませんでした", " voice file(s) could not be rewritten"));
    }

    int findTagRow (const juce::String& tag) const
    {
        for (size_t i = 0; i < tagRows.size(); ++i)
            if (tagRows[i].name == tag)
                return (int) i;
        return -1;
    }

    int countFilesWithTag (const juce::String& tag) const
    {
        int n = 0;
        for (const auto& e : contents.entries)
            if (e.info.tags.contains (tag))
                ++n;
        return n;
    }

    void rewriteFilesWithTag (const juce::String& tag, const std::function<void (VoiceFile::Info&)>& change)
    {
        const auto current = currentFile();
        int failed = 0;
        for (const auto& e : contents.entries)
            if (e.info.tags.contains (tag))
            {
                VoiceFile::Info info;
                if (! VoiceLibrary::rewriteInfo (e.file, change, &info))
                    ++failed;
                else if (e.file == current)
                    notifyCurrent (e.file, &info);
            }
        if (failed > 0)
            showMessage (juce::String (failed) + Lang::tr (" 個の音色ファイルを書き換えられませんでした", " voice file(s) could not be rewritten"));
    }

    void saveCandidates()
    {
        if (! VoiceFile::saveTagCandidates (candidates))
            showMessage (Lang::tr ("タグの一覧を保存できませんでした: ", "Could not save the tag list: ") + VoiceFile::tagFile().getFullPathName());
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LibraryOrganizer)
};
