#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "UIColours.h"
#include "UIFont.h"
#include "VoiceLibrary.h"
#include "FactoryVoices.h"
#include "Lang.h"

// 「Save As」の画面（エディター全体に重ねて表示）。名前・バンク・カテゴリー・タグ・メモを入力する
class VoiceSaveDialog final : public juce::Component
{
public:
    // 保存する内容と保存先。false を返したら（保存に失敗したら）開いたままにする
    std::function<bool (const VoiceFile::Info&, const juce::File&)> onSave;
    std::function<void()> onCancel;

    VoiceSaveDialog()
    {
        styleEditor (nameEditor);
        nameEditor.onTextChange = [this] { confirmOverwrite = false; updateSaveButton(); };
        nameEditor.onReturnKey = [this] { save(); };
        nameEditor.onEscapeKey = [this] { cancel(); };
        addAndMakeVisible (nameEditor);

        bankBox.onChange = [this] { updateFolder(); };
        addAndMakeVisible (bankBox);

        categoryBox.addItem ("(none)", 1);
        categoryBox.addItemList (VoiceFile::categories(), 2);
        addAndMakeVisible (categoryBox);

        styleEditor (commentEditor);
        commentEditor.setMultiLine (true, true);
        commentEditor.setReturnKeyStartsNewLine (true);
        commentEditor.onEscapeKey = [this] { cancel(); };
        addAndMakeVisible (commentEditor);

        for (auto* b : { &saveButton, &cancelButton })
        {
            b->setColour (juce::TextButton::buttonColourId, UIColours::background);
            addAndMakeVisible (*b);
        }
        saveButton.onClick = [this] { save(); };
        cancelButton.onClick = [this] { cancel(); };

        warningLabel.setColour (juce::Label::textColourId, UIColours::accent);
        addAndMakeVisible (warningLabel);
        folderLabel.setColour (juce::Label::textColourId, UIColours::textDim);
        addAndMakeVisible (folderLabel);
    }

    void cancel()
    {
        setVisible (false);
        if (onCancel)
            onCancel();
    }

    // 今の音色の内容で開く
    void open (const VoiceFile::Info& info, const juce::File& file)
    {
        current = info;
        currentFile = file;
        // バンク（音色のフォルダー直下のフォルダー）。今のファイルがあるバンクを選んでおく
        const auto root = VoiceFile::defaultFolder();
        bankNames.clear();
        if (root.isDirectory())
            for (const auto& dir : root.findChildFiles (juce::File::findDirectories, false))
                if (! dir.isHidden())
                    bankNames.add (dir.getFileName());
        bankNames.sortNatural();
        bankBox.clear (juce::dontSendNotification);
        bankBox.addItem (Lang::tr ("Unsorted（音色フォルダーの直下）", "Unsorted (top of the voice folder)"), 1);
        for (int i = 0; i < bankNames.size(); ++i)
            bankBox.addItem (bankNames[i], i + 2);
        const bool outside = file.existsAsFile() && ! file.isAChildOf (root);
        if (outside)
            bankBox.addItem (Lang::tr ("開いたファイルと同じ場所", "Same place as the opened file"), kOutsideId);
        const int bankIndex = bankNames.indexOf (VoiceLibrary::bankOf (file, root));
        bankBox.setSelectedId (outside ? kOutsideId : (file.isAChildOf (root) && bankIndex >= 0 ? bankIndex + 2 : 1),
                               juce::dontSendNotification);
        updateFolder();

        warningLabel.setFont (sentenceFont (12.0f));
        folderLabel.setFont (sentenceFont (12.0f));
        nameEditor.setTextToShowWhenEmpty (Lang::tr ("音色の名前", "Voice name"), UIColours::textDim);
        commentEditor.setTextToShowWhenEmpty (Lang::tr ("メモ（なくてもよい）", "Comment (optional)"), UIColours::textDim);
        nameEditor.setText (info.name == "Init" ? juce::String() : info.name, juce::dontSendNotification);
        const int cat = VoiceFile::categories().indexOf (info.category);
        categoryBox.setSelectedId (cat >= 0 ? cat + 2 : 1, juce::dontSendNotification);
        commentEditor.setText (info.comment, juce::dontSendNotification);

        // タグの候補（候補にないタグが音色に付いていれば、それも並べる）
        auto names = VoiceFile::tagCandidates();
        for (const auto& t : info.tags)
            names.addIfNotAlreadyThere (t);
        tagButtons.clear();
        for (const auto& t : names)
        {
            auto b = std::make_unique<juce::TextButton> (t);
            b->setClickingTogglesState (true);
            b->setToggleState (info.tags.contains (t), juce::dontSendNotification);
            b->setColour (juce::TextButton::buttonColourId, UIColours::background);
            b->setColour (juce::TextButton::buttonOnColourId, UIColours::accent);
            b->setColour (juce::TextButton::textColourOnId, juce::Colours::white);
            b->setWantsKeyboardFocus (false);
            addAndMakeVisible (*b);
            tagButtons.push_back (std::move (b));
        }
        confirmOverwrite = false;
        updateSaveButton();
        setVisible (true);
        toFront (true);
        resized();
        if (isShowing())
        {
            nameEditor.grabKeyboardFocus();
            nameEditor.selectAll();
        }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace UIColours;
        g.fillAll (juce::Colours::black.withAlpha (0.35f));
        const auto box = boxBounds().toFloat();
        g.setColour (panel);
        g.fillRoundedRectangle (box, 8.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (box.reduced (0.5f), 8.0f, 1.0f);

        g.setColour (text);
        g.setFont (uiFont (15.0f, juce::Font::bold));
        g.drawText ("Save As", box.reduced (16.0f, 0.0f).removeFromTop (40.0f), juce::Justification::centredLeft);
        g.setFont (uiFont (13.0f));
        g.setColour (textDim);
        for (const auto& [r, s] : labels)
            g.drawText (s, r, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = boxBounds().reduced (16, 0);
        r.removeFromTop (40);
        labels.clear();
        auto field = [&] (const juce::String& title, int h)
        {
            auto row = r.removeFromTop (h);
            labels.push_back ({ row.removeFromLeft (80), title });
            r.removeFromTop (8);
            return row;
        };
        nameEditor.setBounds (field ("Name", 26));
        bankBox.setBounds (field ("Bank", 26).removeFromLeft (300));
        categoryBox.setBounds (field ("Category", 26).removeFromLeft (180));

        // タグ: 折り返して並べる
        const int tagRows = juce::jmax (1, (int) std::ceil ((double) tagButtons.size() / 5.0));
        auto tags = field ("Tags", tagRows * 28 - 4);
        const int tw = (tags.getWidth() - 4 * 4) / 5;
        for (size_t i = 0; i < tagButtons.size(); ++i)
            tagButtons[i]->setBounds (tags.getX() + (int) (i % 5) * (tw + 4), tags.getY() + (int) (i / 5) * 28, tw, 24);

        commentEditor.setBounds (field ("Comment", 64));
        folderLabel.setBounds (r.removeFromTop (18));
        warningLabel.setBounds (r.removeFromTop (18));
        r.removeFromTop (6);
        auto buttons = r.removeFromTop (28);
        cancelButton.setBounds (buttons.removeFromRight (90));
        buttons.removeFromRight (8);
        saveButton.setBounds (buttons.removeFromRight (110));
    }

    juce::File targetFile() const { return folder.getChildFile (VoiceFile::fileNameFor (nameEditor.getText())); }

    // 確認用ツール向け
    juce::String getWarningText() const { return warningLabel.getText(); }
    void setNameForTest (const juce::String& name) { nameEditor.setText (name, juce::sendNotification); }
    void pressSave() { save(); }

private:
    juce::TextEditor nameEditor, commentEditor;
    juce::ComboBox categoryBox;
    std::vector<std::unique_ptr<juce::TextButton>> tagButtons;
    juce::TextButton saveButton, cancelButton { "Cancel" };
    juce::Label warningLabel, folderLabel;
    std::vector<std::pair<juce::Rectangle<int>, juce::String>> labels;
    VoiceFile::Info current;
    juce::File currentFile, folder;
    juce::ComboBox bankBox;
    juce::StringArray bankNames;
    bool confirmOverwrite = false;
    static constexpr int kOutsideId = 1000;

    // 選んだバンクから保存先のフォルダーを決める。
    // 今のファイルと同じバンクなら、そのファイルのあるフォルダー（下の階層でも）に保存する
    void updateFolder()
    {
        const auto root = VoiceFile::defaultFolder();
        const int id = bankBox.getSelectedId();
        if (id == kOutsideId)
            folder = currentFile.getParentDirectory();
        else if (id >= 2 && juce::isPositiveAndBelow (id - 2, bankNames.size()))
        {
            const auto& bank = bankNames[id - 2];
            folder = currentFile.isAChildOf (root.getChildFile (bank)) ? currentFile.getParentDirectory() : root.getChildFile (bank);
        }
        else
            folder = root;
        folderLabel.setText (Lang::tr ("保存先: ", "Save to: ") + folder.getFullPathName(), juce::dontSendNotification);
        confirmOverwrite = false;
        updateSaveButton();
    }

    juce::Rectangle<int> boxBounds() const
    {
        const int rows = juce::jmax (1, (int) std::ceil ((double) tagButtons.size() / 5.0));
        return getLocalBounds().withSizeKeepingCentre (620, 40 + 34 + 34 + 34 + rows * 28 + 4 + 72 + 18 + 18 + 6 + 28 + 16);
    }

    static void styleEditor (juce::TextEditor& e)
    {
        e.setColour (juce::TextEditor::backgroundColourId, juce::Colours::white);
        e.setColour (juce::TextEditor::textColourId, UIColours::text);
        e.setColour (juce::TextEditor::outlineColourId, UIColours::panelEdge);
        e.setFont (uiFont (14.0f));
    }

    void updateSaveButton()
    {
        const bool hasName = nameEditor.getText().trim().isNotEmpty();
        const auto file = targetFile();
        const bool clash = hasName && file.existsAsFile();  // 開いているファイル自身でも確認する
        saveButton.setEnabled (hasName);
        saveButton.setButtonText (clash && confirmOverwrite ? "Overwrite" : "Save");
        // Factory は更新で上書きされるので、保存先が Factory なら知らせる
        const juce::String factory = FactoryVoices::contains (folder) ? Lang::tr ("Factory は更新で上書きされます。別のバンクに保存してください。", "Factory is overwritten by updates. Save to another bank. ") : juce::String();
        warningLabel.setText (factory
                                  + (! clash ? juce::String()
                                             : (confirmOverwrite ? Lang::tr ("もう一度押すと上書きします: ", "Press again to overwrite: ")
                                                                 : Lang::tr ("同じ名前のファイルがあります: ", "A file with this name exists: "))
                                                   + file.getFileName()),
                              juce::dontSendNotification);
    }

    void save()
    {
        if (nameEditor.getText().trim().isEmpty())
            return;
        const auto file = targetFile();
        if (file.existsAsFile() && ! confirmOverwrite)
        {
            confirmOverwrite = true;
            updateSaveButton();
            return;
        }
        auto info = current;
        info.name = nameEditor.getText().trim();
        const int cat = categoryBox.getSelectedId() - 2;
        info.category = juce::isPositiveAndBelow (cat, VoiceFile::categories().size()) ? VoiceFile::categories()[cat] : juce::String();
        info.tags.clear();
        for (const auto& b : tagButtons)
            if (b->getToggleState())
                info.tags.add (VoiceFile::tagKey (b->getButtonText()));
        info.comment = commentEditor.getText();
        if (file != currentFile)
            info.created = {};  // 別のファイルとして保存するので作成日を付け直す
        if (onSave && onSave (info, file))
            setVisible (false);
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceSaveDialog)
};
